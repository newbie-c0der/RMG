#!/usr/bin/env python3
"""Wire the SUS_PATH UID filter overlay into a merged SUSFS source tree."""

from __future__ import annotations

import re
import shutil
import sys
from pathlib import Path


def replace_once(path: Path, old: str, new: str) -> None:
    text = path.read_text()
    count = text.count(old)
    if count != 1:
        raise SystemExit(f"{path}: expected one patch anchor, found {count}: {old!r}")
    path.write_text(text.replace(old, new, 1))


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit("usage: patch_bakasu_susfs_path_uid.py SUSFS_DIR OVERLAY_DIR")
    root, overlay = map(Path, sys.argv[1:])
    shutil.copy2(overlay / "sus_path_uid_filter.c", root / "sus_path_uid_filter.c")
    shutil.copy2(overlay / "sus_path_uid_filter.h", root / "sus_path_uid_filter.h")

    abi = root / "susfs_abi.h"
    replace_once(
        abi,
        "#define CMD_SUSFS_SET_PRIORITY_UID_FILTER       0x60030",
        "#define CMD_SUSFS_SET_SUS_PATH_UID_FILTER       0x55554\n"
        "#define CMD_SUSFS_SET_PRIORITY_UID_FILTER       0x60030",
    )
    replace_once(
        abi,
        "struct st_susfs_priority_uid_filter {",
        "struct st_susfs_sus_path_uid_filter {\n"
        "\tchar app_strings[SUSFS_APP_STR_BUF_SIZE];\n"
        "\tint err;\n"
        "};\n\n"
        "struct st_susfs_priority_uid_filter {",
    )

    policy = root / "susfs_supercall_policy.c"
    replace_once(
        policy,
        '#include "susfs_priority_uid.h"',
        '#include "susfs_priority_uid.h"\n#include "sus_path_uid_filter.h"',
    )
    replace_once(
        policy,
        "case CMD_SUSFS_ADD_SUS_PATH_LOOP:\n\t\treturn SUSFS_FEAT_SUS_PATH;",
        "case CMD_SUSFS_ADD_SUS_PATH_LOOP:\n"
        "\tcase CMD_SUSFS_SET_SUS_PATH_UID_FILTER:\n"
        "\t\treturn SUSFS_FEAT_SUS_PATH;",
    )
    replace_once(
        policy,
        "\tcase CMD_SUSFS_SET_PRIORITY_UID_FILTER:\n"
        "\t\tsusfs_priority_uid_supercall(arg);",
        "\tcase CMD_SUSFS_SET_SUS_PATH_UID_FILTER:\n"
        "\t\tsusfs_set_sus_path_uid_filter(arg);\n"
        "\t\tbreak;\n"
        "\tcase CMD_SUSFS_SET_PRIORITY_UID_FILTER:\n"
        "\t\tsusfs_priority_uid_supercall(arg);",
    )

    path_c = root / "sus_path.c"
    replace_once(
        path_c,
        '#include "sus_path.h"',
        '#include "sus_path.h"\n#include "sus_path_uid_filter.h"',
    )
    replace_once(
        path_c,
        "    if (!hide_from_apps)\n"
        "        return true;\n"
        "    if (!susfs_is_current_proc_umounted_app())\n"
        "        return false;\n"
        "    return !inode || current_uid().val != inode->i_uid.val;",
        "    if (!hide_from_apps)\n"
        "        return true;\n"
        "    if (!susfs_is_current_proc_umounted_app())\n"
        "        return false;\n"
        "    if (inode && current_uid().val == inode->i_uid.val)\n"
        "        return false;\n"
        "    return !susfs_is_uid_allowed_for_sus_path(current_uid().val % 100000);",
    )
    text = path_c.read_text()
    exit_anchor = re.search(r"void sus_path_exit\(void\)\s*\{", text)
    if not exit_anchor:
        raise SystemExit("sus_path.c: sus_path_exit() anchor not found")
    path_c.write_text(
        text[: exit_anchor.end()]
        + "\n    susfs_path_uid_filter_exit();"
        + text[exit_anchor.end() :]
    )
    print("SUS_PATH UID filter overlay wired")


if __name__ == "__main__":
    main()
