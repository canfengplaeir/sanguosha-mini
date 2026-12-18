#!/usr/bin/env python3
"""从 README.md 的「更新日志」提取指定版本的发布说明。

用法:
    python3 scripts/release_notes.py <version> [readme_path] [out_path]

- <version> 可写 `1.2.3` 或 `v1.2.3`
- 默认读取当前目录 README.md，输出到标准输出；给定 out_path 时写入文件
- 匹配标题形如 `### v1.2.3（2026-12-18）` 的完整章节（到下一个 ### / ## 标题为止）
"""
import re
import sys


def extract_notes(text: str, version: str) -> str:
    version = version.lstrip("vV")
    pattern = re.compile(
        r"^###\s+v" + re.escape(version) + r"(?=[\s（(]|$).*?(?=^###\s+|^##\s+|\Z)",
        re.MULTILINE | re.DOTALL,
    )
    m = pattern.search(text)
    if not m:
        return "v%s" % version
    return m.group(0).strip()


def main() -> int:
    if len(sys.argv) < 2:
        sys.stderr.write(__doc__ or "usage: release_notes.py <version> [readme] [out]\n")
        return 2
    version = sys.argv[1]
    readme_path = sys.argv[2] if len(sys.argv) > 2 else "README.md"
    out_path = sys.argv[3] if len(sys.argv) > 3 else None
    with open(readme_path, "r", encoding="utf-8") as f:
        text = f.read()
    notes = extract_notes(text, version) + "\n"
    if out_path:
        with open(out_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(notes)
    else:
        sys.stdout.write(notes)
    return 0


if __name__ == "__main__":
    sys.exit(main())
