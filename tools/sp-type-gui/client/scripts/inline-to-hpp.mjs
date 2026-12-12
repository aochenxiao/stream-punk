// 把 dist 产物（index.html + assets/*.js + assets/*.css）内联成单文件 HTML，
// 再替换进 ../src/web_index.hpp 的 R"SPHTML(...)SPHTML" raw string。
//
// 用法：在 client 目录下先 `npm run build`，然后 `node scripts/inline-to-hpp.mjs`。
// 前置：dist/index.html 必须含 `window.SP_TOKEN = "__SP_TOKEN__";` 占位符，
//       main.cpp 的 inject_token 会把它替换成真实 token。

import { readFileSync, writeFileSync, readdirSync, existsSync } from "fs";
import { resolve, dirname } from "path";
import { fileURLToPath } from "url";

const __dirname = dirname(fileURLToPath(import.meta.url));
const clientDir = resolve(__dirname, "..");
const distDir = resolve(clientDir, "dist");
const assetsDir = resolve(distDir, "assets");
const hppPath = resolve(clientDir, "../src/web_index.hpp");

if (!existsSync(resolve(distDir, "index.html"))) {
  console.error("ERROR: dist/index.html 不存在，先 npm run build");
  process.exit(1);
}

// 1) 读 dist/index.html
let html = readFileSync(resolve(distDir, "index.html"), "utf8");

// 2) 内联 JS（ESM）
const jsFile = readdirSync(assetsDir).find((f) => f.endsWith(".js"));
if (!jsFile) {
  console.error("ERROR: dist/assets 下没有 .js");
  process.exit(1);
}
const js = readFileSync(resolve(assetsDir, jsFile), "utf8");
// 转义 </script>，避免提前闭合 HTML 脚本标签（JS 语义不变）
const safeJs = js.replace(/<\/script/gi, "<\\/script");
const jsTagRe = /<script type="module"[^>]*src="[^"]*"><\/script>/;
if (!jsTagRe.test(html)) {
  console.error("ERROR: dist/index.html 里没找到 module script 标签");
  process.exit(1);
}
// 注意：replace 第二参必须是函数形式——字符串形式的替换串里若含 `$&`/`$1` 等
//（React 产物里就有 replace(ne,"$&/")），会被解释为替换模式，污染注入 JS。
html = html.replace(jsTagRe, () => `<script type="module">${safeJs}</script>`);

// 3) 内联 CSS
const cssFile = readdirSync(assetsDir).find((f) => f.endsWith(".css"));
if (cssFile) {
  const css = readFileSync(resolve(assetsDir, cssFile), "utf8");
  const safeCss = css.replace(/<\/style/gi, "<\\/style");
  const cssTagRe = /<link rel="stylesheet"[^>]*href="[^"]*"[^>]*>/;
  if (cssTagRe.test(html)) {
    html = html.replace(cssTagRe, () => `<style>${safeCss}</style>`);
  }
}

// 4) 校验 SP_TOKEN 占位符还在
if (!html.includes('window.SP_TOKEN = "__SP_TOKEN__"')) {
  console.error("ERROR: 内联后丢失 window.SP_TOKEN 占位符，请检查 index.html");
  process.exit(1);
}

// 5) 生成 web_index.hpp：把 HTML 拆成多个小 raw string。
//    原因：MSVC 对单个字符串字面量有字节上限（C2026），300KB 的单条 R"..." 直接编译失败；
//    MinGW 没这个限制，所以之前只在 Windows/MSVC 上暴露。
const CHUNK_CHARS = 8000;
const parts = [];
for (let i = 0; i < html.length; ) {
  let end = Math.min(html.length, i + CHUNK_CHARS);
  // 不要从 surrogate pair 中间切，否则 UTF-8 编码会出现替换字符
  if (end < html.length) {
    const c = html.charCodeAt(end - 1);
    if (c >= 0xd800 && c <= 0xdbff) end -= 1;
  }
  parts.push(html.slice(i, end));
  i = end;
}
if (parts.some((p) => p.includes(')SPHTML"'))) {
  console.error('ERROR: HTML 内容里出现了 )SPHTML" 结束标记，请更换 raw string 分隔符');
  process.exit(1);
}
const partCode = parts.map((p) => `    R"SPHTML(${p})SPHTML",`).join("\n");
const totalBytes = Buffer.byteLength(html, "utf8");
const newHpp = `// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
#pragma once

// 由 client/scripts/inline-to-hpp.mjs 生成，勿手改。
// HTML 拆成 ${parts.length} 段 raw string，规避 MSVC 单字符串字面量上限。

#include <string>

namespace sp_type_gui {

namespace detail {
inline constexpr char const* kHtmlParts[] = {
${partCode}
};
} // namespace detail

inline std::string const& web_index_html() {
    static std::string const page = [] {
        std::string s;
        s.reserve(${totalBytes});
        for (char const* p : detail::kHtmlParts) s += p;
        return s;
    }();
    return page;
}

} // namespace sp_type_gui
`;
writeFileSync(hppPath, newHpp);

console.log(
  `OK: 内联完成 -> html ${(html.length / 1024).toFixed(1)}KB, hpp ${(newHpp.length / 1024).toFixed(1)}KB`,
);
