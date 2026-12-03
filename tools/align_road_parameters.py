"""Build three aligned RoadParamDB files without touching the running installation."""

import argparse
import json
import math
import sqlite3
from collections import Counter
from contextlib import closing
from pathlib import Path
from tempfile import TemporaryDirectory


STANDARDS = ("城镇道路", "等级公路2018", "低等级农村公路")
PATCH = Path(__file__).with_name("road_parameter_parity_data.json")


def same(left, right):
    if isinstance(right, (int, float)):
        return isinstance(left, (int, float)) and math.isclose(left, right, rel_tol=1e-6, abs_tol=1e-7)
    return left == right


def align(source, destination):
    patch = json.loads(PATCH.read_text(encoding="utf-8"))
    sources = {standard: (source / (standard + ".db")).resolve(strict=True) for standard in STANDARDS}
    counts = Counter()
    # 在目标同盘临时目录完成所有核对；失败不发布任何数据库。
    if destination.exists():
        raise FileExistsError(destination)
    with TemporaryDirectory(prefix="road-param-", dir=destination.parent) as temporary:
        stage = Path(temporary) / destination.name
        stage.mkdir()
        for standard, input_file in sources.items():
            with closing(sqlite3.connect(input_file.as_uri() + "?mode=ro", uri=True)) as src:
                with closing(sqlite3.connect(stage / input_file.name)) as db, db:
                    src.backup(db)
                    db.text_factory = lambda raw: raw.decode("gb18030")
                    db.row_factory = sqlite3.Row
                    rows = {}
                    for name, table, keys, column, before, after in patch:
                        if name != standard:
                            continue
                        # 表名、字段名来自同版本随程序发布的清单，不接收命令行 SQL。
                        if table not in rows:
                            rows[table] = list(db.execute(f"SELECT * FROM {table}"))
                        match = [row for row in rows[table] if all(row[key] == value for key, value in keys.items())]
                        if len(match) != 1:
                            raise ValueError(f"{name} {keys}: 需要且只能找到一条配置，实际 {len(match)} 条")
                        row = match[0]
                        if same(row[column], after):
                            continue
                        if not same(row[column], before):
                            raise ValueError(f"{name} {keys} {column}: 现值 {row[column]!r} 与已核对版本不同")
                        result = db.execute(f"UPDATE {table} SET {column} = ? WHERE ID = ?", (after, row["ID"]))
                        if result.rowcount != 1:
                            raise ValueError(f"{name} {keys} {column}: 更新未命中唯一记录")
                        readback = db.execute(f"SELECT {column} FROM {table} WHERE ID = ?", (row["ID"],)).fetchone()[0]
                        if not same(readback, after):
                            raise ValueError(f"{name} {keys} {column}: 更新后校验失败")
                        counts[standard] += 1
                    if db.execute("PRAGMA quick_check").fetchone()[0] != "ok":
                        raise ValueError(f"{standard}: SQLite 校验失败")
        stage.rename(destination)
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="现有 RoadParamDB 目录（只读）")
    parser.add_argument("destination", type=Path, help="全新的输出目录，不覆盖正在使用的参数库")
    args = parser.parse_args()
    counts = align(args.source, args.destination.resolve())
    for standard in STANDARDS:
        print(f"{standard}: {counts[standard]} 个字段更新")


if __name__ == "__main__":
    main()
