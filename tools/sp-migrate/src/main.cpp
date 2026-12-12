// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
// ============================================================
// main.cpp — sp-migrate 命令行工具
//
// 用法：
//   sp-migrate list    --archive <versions.dat>
//   sp-migrate info    --archive <versions.dat>
//   sp-migrate preview --archive <versions.dat> --in <old_record.bin> [--to <ver>] [--rules <file>]
//   sp-migrate convert --archive <versions.dat> --in <old_record.bin> --out <new_record.bin>
//                      [--to <ver>] [--rules <file>]
//
//   输入数据文件为完整记录（SPV1 数据头 + body）；typeID/structVer 从数据头读取。
//   --to 0（默认）= 转换到该类型的最新版本。
//   --rules 文件：每行一条语义换算规则，格式  <member> <fromType> <toType> <scale>，
//                 "-" 表示通配。示例：  speed f64 f64 3.6
// ============================================================

#include "sp_migrate/sp_migrate.hpp"

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kRecordMagic = 0x53505631u;  // "SPV1"

std::vector<uint8_t> readFile(std::string const& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw sp_migrate::Error("cannot open file: " + path);
    return { std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>() };
}

void writeFile(std::string const& path, std::vector<uint8_t> const& data) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) throw sp_migrate::Error("cannot write file: " + path);
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
}

bool parseRecordHeader(std::span<const uint8_t> rec, uint32_t& typeID, uint32_t& structVer) {
    if (rec.size() < 16) return false;
    uint32_t magic;
    std::memcpy(&magic, rec.data(), 4);
    if (magic != kRecordMagic) return false;
    std::memcpy(&typeID, rec.data() + 8, 4);
    std::memcpy(&structVer, rec.data() + 12, 4);
    return true;
}

std::vector<sp_migrate::ConvertRule> parseRules(std::string const& path) {
    std::vector<sp_migrate::ConvertRule> rules;
    std::ifstream f(path);
    if (!f) throw sp_migrate::Error("cannot open rules file: " + path);
    std::string line;
    while (std::getline(f, line)) {
        // 去首尾空白
        size_t b = line.find_first_not_of(" \t\r\n");
        if (b == std::string::npos) continue;
        size_t e = line.find_last_not_of(" \t\r\n");
        line = line.substr(b, e - b + 1);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        sp_migrate::ConvertRule r;
        std::string from, to;
        if (!(iss >> r.member >> from >> to >> r.scale))
            throw sp_migrate::Error("bad rules line: " + line);
        if (r.member == "-") r.member.clear();
        if (from != "-") r.fromType = from;
        if (to != "-") r.toType = to;
        rules.push_back(std::move(r));
    }
    return rules;
}

void printUsage() {
    std::cout <<
        "sp-migrate — StreamPunk 数据版本演进转换工具\n"
        "\n"
        "用法:\n"
        "  sp-migrate list    --archive <file> [--type <id>]\n"
        "  sp-migrate info    --archive <file>\n"
        "  sp-migrate preview --archive <file> --in <record.bin> [--to <ver>] [--rules <file>]\n"
        "  sp-migrate convert --archive <file> --in <record.bin> --out <new.bin> [--to <ver>] [--rules <file>]\n"
        "\n"
        "选项:\n"
        "  -a, --archive <file>   元数据存档（versions.dat）\n"
        "  -i, --in <file>        输入：完整记录（SPV1 数据头 + body）\n"
        "  -o, --out <file>       输出：转换后的完整记录\n"
        "  -t, --to <ver>         目标 structVer（0 = 最新版本，默认）\n"
        "  -T, --type <id>        list 时按 typeID 过滤\n"
        "  -r, --rules <file>     语义换算规则文件（每行: <member> <from> <to> <scale>，'-' 通配）\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { printUsage(); return 1; }

    std::string cmd = argv[1];
    std::string archive, inFile, outFile, rulesFile;
    uint32_t toVer = 0, typeFilter = 0;
    bool haveType = false;

    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            return (i + 1 < argc) ? std::string(argv[++i]) : std::string();
        };
        if (a == "--archive" || a == "-a") archive = next();
        else if (a == "--in" || a == "-i") inFile = next();
        else if (a == "--out" || a == "-o") outFile = next();
        else if (a == "--to" || a == "-t") toVer = static_cast<uint32_t>(std::stoul(next()));
        else if (a == "--type" || a == "-T") { typeFilter = static_cast<uint32_t>(std::stoul(next())); haveType = true; }
        else if (a == "--rules" || a == "-r") rulesFile = next();
        else { std::cerr << "unknown option: " << a << "\n"; printUsage(); return 1; }
    }

    try {
        if (cmd == "list" || cmd == "info") {
            if (archive.empty()) throw sp_migrate::Error("--archive required");
            auto arc = sp_migrate::loadArchiveFile(archive);
            auto vs = sp_migrate::listVersions(arc);
            size_t shown = 0;
            for (auto const& v : vs) {
                if (haveType && v.typeID != typeFilter) continue;
                std::cout << "typeID=" << v.typeID << "  " << v.className
                          << "  structVer=" << v.structVer
                          << "  fingerprint=" << v.fingerprint << "\n";
                ++shown;
            }
            if (cmd == "info")
                std::cout << "total versions: " << vs.size() << " (filtered: " << shown << ")\n";
        } else if (cmd == "preview") {
            if (archive.empty() || inFile.empty()) throw sp_migrate::Error("--archive and --in required");
            auto arc = sp_migrate::loadArchiveFile(archive);
            auto rec = readFile(inFile);
            uint32_t typeID = 0, fromVer = 0;
            if (!parseRecordHeader(rec, typeID, fromVer))
                throw sp_migrate::Error("input is not a SPV1 record");
            auto rules = rulesFile.empty() ? std::vector<sp_migrate::ConvertRule>{}
                                           : parseRules(rulesFile);
            auto p = sp_migrate::previewMigration(arc, typeID, fromVer, toVer, rules);
            std::cout << "typeID=" << typeID << "  from=" << fromVer
                      << "  to=" << (toVer == 0 ? 0 : toVer) << "\n";
            std::cout << "dropped      :";
            if (p.dropped.empty()) std::cout << " (none)";
            for (auto const& s : p.dropped) std::cout << " " << s;
            std::cout << "\nfilledDefault:";
            if (p.filledDefault.empty()) std::cout << " (none)";
            for (auto const& s : p.filledDefault) std::cout << " " << s;
            std::cout << "\n";
        } else if (cmd == "convert") {
            if (archive.empty() || inFile.empty() || outFile.empty())
                throw sp_migrate::Error("--archive, --in and --out required");
            auto arc = sp_migrate::loadArchiveFile(archive);
            auto rec = readFile(inFile);
            auto rules = rulesFile.empty() ? std::vector<sp_migrate::ConvertRule>{}
                                           : parseRules(rulesFile);
            auto res = sp_migrate::migrateRecord(arc, rec, toVer, rules);
            writeFile(outFile, res.bytes);
            std::cout << "converted " << inFile << " (" << rec.size() << " bytes)"
                      << " -> " << outFile << " (" << res.bytes.size() << " bytes)\n";
            std::cout << "dropped      :";
            if (res.dropped.empty()) std::cout << " (none)";
            for (auto const& s : res.dropped) std::cout << " " << s;
            std::cout << "\nfilledDefault:";
            if (res.filledDefault.empty()) std::cout << " (none)";
            for (auto const& s : res.filledDefault) std::cout << " " << s;
            std::cout << "\n";
        } else {
            std::cerr << "unknown command: " << cmd << "\n";
            printUsage();
            return 1;
        }
        return 0;
    } catch (std::exception const& e) {
        std::cerr << "sp-migrate: " << e.what() << "\n";
        return 1;
    }
}
