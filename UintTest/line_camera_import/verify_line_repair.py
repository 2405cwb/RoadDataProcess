"""只读核验本批六个工程的导入结果。参数：包含六份已导入副本的目录。"""
from contextlib import closing
from pathlib import Path
import re
import sqlite3
import sys
from decimal import Decimal

# 工程开始时刻：路面张数、上行起点（下行本批均应回推）。
CASES = {"170656": (629, 6), "130753": (521, 6),
         "154830": (526, None), "112248": (548, None),
         "015448": (1235, 9), "033814": (1201, 9)}


def field(path, key):
    text = path.read_text(encoding="utf-8-sig")
    values = re.findall(rf"^{key}[：=](.+)$", text, re.M)
    assert len(values) == 1, (path, key)
    return values[0].strip()


def stake(value):
    return f"K{int(value // 1000):04d}+{value % 1000:07.3f}"


def verify(root, count, start):
    length = Decimal("2.4") * count
    begin, end = (length, Decimal(0)) if start is None else (Decimal(start), length + start)
    assert len(list((root / "RoadImg/Camera0").rglob("*.jpg"))) == count
    for key, value in (("工程起点桩号", begin), ("工程终点道路标识桩号", end), ("工程总里程数", length)):
        assert field(root / "ProjectInfo.txt", key) == stake(value), (root, key)
    for key, value in (("起始里程", begin), ("结束里程", end)):
        assert Decimal(field(root / "工程信息.ini", key)) == value
    for key, value in (("StreetDis", "6"), ("StreetDis2", "6"), ("RoadDis", "2")):
        assert field(root / "Setting.ini", key) == value
    for name in ("Dmi2Mile.txt", "MileStoneCaliInfo.txt"):
        assert list(map(Decimal, (root / name).read_text().split())) == [0, begin, length, end]
    database, = (root / "成果数据").rglob("成果.db")
    with closing(sqlite3.connect(database.as_uri() + "?mode=ro", uri=True)) as db:
        settings = db.execute("SELECT BegMile,EndMile,RoadLength FROM SETTING_INFO").fetchall()
        assert settings == [(float(begin), float(end), 2.4)]
        piles = db.execute("SELECT EnclMile,TrueMile FROM MILEAGE_PILE ORDER BY EnclMile").fetchall()
        assert piles == [(0, float(begin)), (float(length), float(end))]
    backup = max(root.glob("里程修复备份_*"))
    assert "参数修复完成" in (backup / "修复记录.txt").read_text(encoding="utf-8")
    for name in ("ProjectInfo.txt", "工程信息.ini", "Setting.ini", "Dmi2Mile.txt", "MileStoneCaliInfo.txt"):
        assert (backup / (name + ".bak")).is_file()
    print(root.name[-6:], begin, end, length, "OK")


if __name__ == "__main__":
    samples = Path(sys.argv[1]).resolve(strict=True)
    for suffix, args in CASES.items():
        project, = [p for p in samples.rglob("G5001_*_" + suffix) if p.is_dir()]
        verify(project, *args)
