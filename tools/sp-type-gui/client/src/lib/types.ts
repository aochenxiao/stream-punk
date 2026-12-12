// 与后端 /api/* 返回结构对齐的类型定义

export interface TypeSummary {
  key: string;
  typeId: number;
  className: string;
  status: string; // active | deleted | draft
  protection: string; // allow | ask | deny
  objectId: number;
  currentVersion: number;
  fieldCount: number;
  aliases: string[];
}

export interface FieldRecord {
  index: number;
  name: string;
  type: string;
  defaultValue: string;
  opaqueCpp?: boolean;
  objectId?: number;
  protection?: string;
  effectiveProtection?: string;
}

export interface TypeDetail {
  type: TypeSummary;
  fields: FieldRecord[];
  deletedFields: FieldRecord[];
  versions: number[];
  policy: {
    fingerprint: string;
    default: boolean;
    signed: boolean;
    signedBy: string;
    signedAt: string;
  };
}

export interface SnapshotDiff {
  ok: boolean;
  from: number;
  to: number | "current";
  added: string[];
  removed: string[];
  renamed: { from: string; to: string }[];
  typeChanged: { name: string; from: string; to: string }[];
  reordered: { name: string; fromIndex: number; toIndex: number }[];
}

export type ViewName = "overview" | "editor" | "evolution";

export interface Workspace {
  root: string;
  name: string;
}

export interface Proposal {
  id: string;
  key: string;
  field: string;
  op: string;
  oldValue: string;
  newValue: string;
  reason: string;
  status: string; // pending | approved | consumed
  approvedBy: string;
  createdAt: string;
}
