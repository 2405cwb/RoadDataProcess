"""Check PWI routing and the workbook contract without a production project."""
from pathlib import Path
import re
import unittest
from xml.etree import ElementTree
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "hnRoadDataProcess"


class PwiReports(unittest.TestCase):
    def test_pwi_uses_mtd_only_but_independent_mpd_still_uses_mpd(self):
        text = (SOURCE / "hnOutExcelManage.cpp").read_text(encoding="utf-8-sig")
        routes = (
            ("outBigRectExcel2018", 1),
            ("outExcelSmallRectDegreeRoad2018", 1),
            ("outDesignExcel2018", 1),
            ("outExcelCityRoad", 5),
            ("outExcelDesignCityRoad", 5),
        )
        for function, case in routes:
            with self.subTest(function=function):
                body = text.split("void hnOutExcelManage::" + function + "(", 1)[1]
                branch = re.search(rf"(?m)^\s*case\s+{case}:.*?\n\s*break;", body, re.S).group()
                self.assertIn("outPwiReport(", branch)
                self.assertNotIn("exportGZSD_MPD_PJDJJLB(", branch)
        shared = text.split("void hnOutExcelManage::outPwiReport(", 1)[1].split("bool hnOutExcelManage::exportLMMHPJDJB(", 1)[0]
        self.assertIn("equipment.SMTD = true", shared)
        self.assertIn("if (!initSegmentInterval(", shared)
        self.assertIn("exportLMMHPJDJB(", shared)
        self.assertNotIn("equipment.MPD", shared)
        self.assertIn("exportGZSD_MPD_PJDJJLB(saveExcelDir,", text)

    def test_pwi_workbook_uses_linked_cells_and_keeps_city_grade_summary(self):
        text = (SOURCE / "hnOutExcelManage.cpp").read_text(encoding="utf-8-sig")
        writer = text.split("bool hnOutExcelManage::exportLMMHPJDJB(", 1)[1].split("bool hnOutExcelManage::exportIRIexcel(", 1)[0]
        for marker in ("左MTD", "右MTD", "基准MTD", "PWI.xlsx", "道路等级", "评价等级汇总",
                       'formula.wearRate(nRow)', 'formula.score(QString("H%1")',
                       'formula.grade(QString("I%1")', 'SUMIF(Sheet1!J4:J%1'):
            self.assertIn(marker, writer)
        formula = (SOURCE / "hnPwiReportFormula.h").read_text(encoding="utf-8-sig")
        self.assertIn("parameters.strPWILevel", formula)
        self.assertNotIn("strRDILevel", formula)

    def test_supported_templates_have_required_cells(self):
        directory = ROOT / "bin/Release-x64/报表模板"
        if not directory.is_dir():
            self.skipTest("Release template directory is not installed")
        for road, modes in (("城镇道路", ("人工模式", "设计模式")),
                            ("等级公路 JTG H20-2018", ("人工模式", "设计模式", "自动化模式"))):
            for mode in modes:
                with self.subTest(road=road, mode=mode):
                    path = directory / road / mode / "单项指标出表/路面磨耗评价等级记录表.xlsx"
                    with ZipFile(path) as book:
                        sheet = ElementTree.fromstring(book.read("xl/worksheets/sheet1.xml"))
                    cells = {cell.get("r") for cell in sheet.findall(".//{*}c")}
                    required = {column + "4" for column in "ABCDEFGHIJKLM"} | {
                        column + "2" for column in "EFGKLM"
                    }
                    self.assertTrue(required <= cells)


if __name__ == "__main__":
    unittest.main()
