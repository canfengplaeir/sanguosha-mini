#!/usr/bin/env python3
"""校验 VERSION 与 README.md 更新日志的一致性（CI 版本门禁）。

用法:
    python3 scripts/check_version.py [--version-file PATH] [--readme PATH]
                                     [--release-notes PATH]
    python3 scripts/check_version.py --check-self

校验项:
  1. VERSION 必须为单行合法语义化版本 MAJOR.MINOR.PATCH（无 v 前缀、无 BOM、无多余空行）；
  2. README.md 存在「## 更新日志」章节，且其中第一条 ### v<version> 的版本与 VERSION 一致；
  3. 复用 scripts/release_notes.py 的 extract_notes 逻辑，提取出的该版本说明正文非空。

退出码: 0 通过；1 校验失败；2 用法/IO 错误。
"""
import argparse
import importlib.util
import re
import subprocess
import sys
import tempfile
from pathlib import Path

# 只校验不写字节码，避免在 scripts/ 下留下 __pycache__（保持工作区干净）
sys.dont_write_bytecode = True

SEMVER_RE = re.compile(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)")
CHANGELOG_HEADING_RE = re.compile(r"^##\s+更新日志\s*$", re.MULTILINE)
ENTRY_HEADING_RE = re.compile(r"^###\s+v([0-9]+\.[0-9]+\.[0-9]+)(?=[\s（(]|$)", re.MULTILINE)


def load_release_notes(path: Path):
    """按路径加载 scripts/release_notes.py（仅标准库，不依赖当前工作目录）。"""
    spec = importlib.util.spec_from_file_location("sgs_release_notes", str(path))
    if spec is None or spec.loader is None:
        raise RuntimeError("cannot create module spec for %s" % path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_version(version_file, readme_file, release_notes_file):
    """返回 (errors, info)；errors 为空表示校验通过。"""
    errors = []
    info = {"version": None, "body_chars": 0}
    try:
        raw = Path(version_file).read_bytes()
    except OSError as exc:
        return ["无法读取 VERSION 文件 %s: %s" % (version_file, exc)], info
    if raw.startswith(b"\xef\xbb\xbf"):
        errors.append("VERSION 含 UTF-8 BOM（应使用 UTF-8 无 BOM）")
        raw = raw[3:]
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        return errors + ["VERSION 不是合法 UTF-8: %s" % exc], info
    m = re.fullmatch(r"([^\r\n]+)\n?", text)
    if not m:
        errors.append("VERSION 必须为单行版本号（不能包含空行或仅空白行）")
        return errors, info
    version = m.group(1)
    if not SEMVER_RE.fullmatch(version):
        errors.append("VERSION 格式非法：%r（应为 MAJOR.MINOR.PATCH，无 v 前缀、无前导零）" % version)
        return errors, info
    info["version"] = version
    try:
        readme = Path(readme_file).read_text(encoding="utf-8")
    except OSError as exc:
        return errors + ["无法读取 README 文件 %s: %s" % (readme_file, exc)], info
    heading = CHANGELOG_HEADING_RE.search(readme)
    if not heading:
        errors.append("README.md 缺少「## 更新日志」章节")
        return errors, info
    rest = readme[heading.end():]
    nxt = re.search(r"^##\s+", rest, re.MULTILINE)
    section = rest[:nxt.start()] if nxt else rest
    entries = list(ENTRY_HEADING_RE.finditer(section))
    if not entries:
        errors.append("「## 更新日志」章节内没有任何 ### vX.Y.Z 条目")
        return errors, info
    top_version = entries[0].group(1)
    if top_version != version:
        errors.append("更新日志顶部版本 v%s 与 VERSION %s 不一致" % (top_version, version))
    if not any(e.group(1) == version for e in entries):
        errors.append("更新日志缺少 ### v%s 条目" % version)
    try:
        notes_mod = load_release_notes(Path(release_notes_file))
    except Exception as exc:  # noqa: BLE001 - 加载失败需要转成校验错误信息
        errors.append("无法加载 release_notes.py: %s" % exc)
        return errors, info
    notes = notes_mod.extract_notes(readme, version)
    if not notes or notes.strip() == "v" + version:
        errors.append("未能从 README 更新日志提取 v%s 的发布说明" % version)
    else:
        body = "\n".join(notes.splitlines()[1:]).strip()
        info["body_chars"] = len(body)
        if not body:
            errors.append("### v%s 更新日志正文为空" % version)
    return errors, info


def run_self_test():
    """内置正反自测：以临时目录构造 VERSION/README，调用真实 CLI 校验退出码。"""
    script = str(Path(__file__).resolve())
    base_readme = (
        "# 测试 README\n\n"
        "## 更新日志\n\n"
        "### v1.2.10（2026-12-19）\n\n"
        "- 修复若干问题。\n\n"
        "### v1.2.9（2026-12-18）\n\n"
        "- 历史版本。\n\n"
        "## 目录结构\n\n"
        "### v9.9.9（2099-01-01）\n\n"
        "- 不在更新日志章节内的标题不应被当作顶部条目。\n"
    )
    cases = [
        ("valid", b"1.2.10\n", base_readme, 0),
        ("valid-no-trailing-newline", b"1.2.10", base_readme, 0),
        ("missing-entry", b"1.2.11\n", base_readme, 1),
        ("top-order-mismatch", b"1.2.9\n", base_readme, 1),
        ("v-prefix", b"v1.2.10\n", base_readme, 1),
        ("not-semver", b"1.2\n", base_readme, 1),
        ("leading-zero", b"01.2.10\n", base_readme, 1),
        ("extra-blank-line", b"1.2.10\n\n", base_readme, 1),
        ("crlf", b"1.2.10\r\n", base_readme, 1),
        ("bom", b"\xef\xbb\xbf1.2.10\n", base_readme, 1),
        ("empty-body", b"1.2.10\n",
         "# T\n\n## 更新日志\n\n### v1.2.10（2026-12-19）\n\n### v1.2.9（2026-12-18）\n\n- 旧。\n", 1),
        ("missing-changelog-section", b"1.2.10\n", "# T\n\n### v1.2.10（2026-12-19）\n\n- 无章节。\n", 1),
        ("entry-outside-section-only", b"9.9.9\n", base_readme, 1),
    ]
    failed = 0
    with tempfile.TemporaryDirectory(prefix="sgs_check_version_") as td:
        td_path = Path(td)
        vf = td_path / "VERSION"
        rf = td_path / "README.md"
        for name, version_bytes, readme_text, expect_rc in cases:
            vf.write_bytes(version_bytes)
            rf.write_bytes(readme_text.encode("utf-8"))
            proc = subprocess.run(
                [sys.executable, script, "--version-file", str(vf), "--readme", str(rf)],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            )
            out_text = proc.stdout.decode("utf-8", errors="replace")
            err_text = proc.stderr.decode("utf-8", errors="replace")
            ok = proc.returncode == expect_rc
            if not ok:
                failed += 1
                sys.stderr.write("check_version --check-self: FAIL [%s] expected rc=%d got rc=%d\n%s%s\n"
                                 % (name, expect_rc, proc.returncode, out_text, err_text))
    if failed:
        sys.stderr.write("check_version --check-self: FAILED (%d/%d cases)\n" % (failed, len(cases)))
        return 1
    sys.stdout.write("check_version --check-self: OK (%d cases)\n" % len(cases))
    return 0


def main(argv=None):
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description="校验 VERSION 与 README.md 更新日志一致性")
    parser.add_argument("--version-file", default=str(root / "VERSION"))
    parser.add_argument("--readme", default=str(root / "README.md"))
    parser.add_argument("--release-notes", default=str(root / "scripts" / "release_notes.py"))
    parser.add_argument("--check-self", action="store_true", help="运行内置正反用例自测")
    args = parser.parse_args(argv)
    if args.check_self:
        return run_self_test()
    errors, info = check_version(args.version_file, args.readme, args.release_notes)
    if errors:
        for err in errors:
            sys.stderr.write("check_version: ERROR: %s\n" % err)
        sys.stderr.write("check_version: FAILED (VERSION 与 README 更新日志校验未通过)\n")
        return 1
    sys.stdout.write("check_version: OK (VERSION=%s, README 更新日志顶部 ### v%s 一致, 正文 %d 字符)\n"
                     % (info["version"], info["version"], info["body_chars"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
