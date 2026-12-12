// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type 错误码实现（T-10）

    这里的文本只用于日志与 GUI 展示，**不参与 CLI 的对外文本契约**：
    CLI 的 stderr 文本仍然来自各模块原有的中文说明，退出码由 is_usage_error() 单独决定。
    因此调整本文件的措辞不会影响任何命令的输出。
*/

#include "sp_type/error_code.hpp"

namespace sp_type {

char const* to_string(ErrorCode c) {
    switch (c) {
    case ErrorCode::Ok:                return "OK";
    case ErrorCode::InvalidArgument:   return "INVALID_ARGUMENT";
    case ErrorCode::RecordInvalid:     return "RECORD_INVALID";
    case ErrorCode::FileNameMismatch:  return "FILE_NAME_MISMATCH";
    case ErrorCode::AlreadyExists:     return "ALREADY_EXISTS";
    case ErrorCode::KeyImmutable:      return "KEY_IMMUTABLE";
    case ErrorCode::TypeIdImmutable:   return "TYPE_ID_IMMUTABLE";
    case ErrorCode::TypeIdConflict:    return "TYPE_ID_CONFLICT";
    case ErrorCode::TombstoneRevive:   return "TOMBSTONE_REVIVE";
    case ErrorCode::AliasMissing:      return "ALIAS_MISSING";
    case ErrorCode::KeyDuplicate:      return "KEY_DUPLICATE";
    case ErrorCode::TypeIdDuplicate:   return "TYPE_ID_DUPLICATE";
    case ErrorCode::ObjectIdDuplicate: return "OBJECT_ID_DUPLICATE";
    case ErrorCode::ObjectIdImmutable: return "OBJECT_ID_IMMUTABLE";
    case ErrorCode::VersionConflict:   return "VERSION_CONFLICT";
    case ErrorCode::ChangeRejected:    return "CHANGE_REJECTED";
    case ErrorCode::NotFound:          return "NOT_FOUND";
    case ErrorCode::ConfigInvalid:     return "CONFIG_INVALID";
    case ErrorCode::IoError:           return "IO_ERROR";
    case ErrorCode::FingerprintMismatch: return "FINGERPRINT_MISMATCH";
    case ErrorCode::LockTimeout:       return "LOCK_TIMEOUT";
    case ErrorCode::IoRetryable:       return "IO_RETRYABLE";
    case ErrorCode::ProtectionDenied:  return "PROTECTION_DENIED";
    case ErrorCode::ApprovalRequired:  return "APPROVAL_REQUIRED";
    case ErrorCode::ApprovalMismatch:  return "APPROVAL_MISMATCH";
    }
    // 枚举越界（不会有正常路径走到这里）返回一个显式未知值，便于日志排查
    return "UNKNOWN";
}

bool is_usage_error(ErrorCode c) {
    // 只有「调用方把参数写错了」才算用法问题（CLI 退出码 2）。
    // 记录校验失败、冲突、未找到、IO、指纹不匹配、锁超时、可重试 IO 都是运行期错误（退出码 1）。
    return c == ErrorCode::InvalidArgument;
}

} // namespace sp_type
