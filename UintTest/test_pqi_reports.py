"""Regression checks for the 2018 grade-road PQI export routes."""
from pathlib import Path
import unittest
from xml.etree import ElementTree
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "hnRoadDataProcess"


class PqiReports(unittest.TestCase):
    def test_all_modes_select_data_after_segmentation(self):
        routes = (SRC / "hnOutExcelManage.cpp").read_text("utf-8-sig")
        for mode in ("outBigRectExcel2018", "outExcelSmallRectDegreeRoad2018", "outDesignExcel2018"):
            with self.subTest(mode=mode):
                body = routes.split("void hnOutExcelManage::" + mode + "(", 1)[1]
                branch = body.split("case 7:", 1)[1].split("break;", 1)[0]
                self.assertIn("setEquip.PQI = true", branch)
                self.assertIn("if (!initSegmentInterval(", branch)
                for metric in ("MPD", "SMTD", "RUT", "JUMP", "JHXX"):
                    self.assertNotIn("setEquip." + metric, branch)

    def test_standalone_jump_requires_scoring_parameters(self):
        source = (SRC / "hnOutExcelMileManage.cpp").read_text("gbk")
        needs = source.split("const bool needsRoadParameters =", 1)[1].split(";", 1)[0]
        self.assertIn("m_equipMentList.JUMP", [term.strip() for term in needs.split("||")])
        routes = (SRC / "hnOutExcelManage.cpp").read_text("utf-8-sig")
        for mode in ("outBigRectExcel2018", "outExcelSmallRectDegreeRoad2018", "outDesignExcel2018"):
            branch = routes.split("void hnOutExcelManage::" + mode + "(", 1)[1].split("case 5:", 1)[1]
            setup = branch.split("exportLMTCPJDJJLB(", 1)[0]
            self.assertIn("setEquip.JUMP = true", setup)
            self.assertIn("if (!initSegmentInterval(", setup)

    def test_jump_detail_uses_its_own_intervals(self):
        source = (SRC / "hnOutExcelMileManage.cpp").read_text("gbk")
        speed = source.split("::writeSpeedValue(", 1)[1].split("::writePbiValue(", 1)[0]
        self.assertNotIn("m_roadSplietVec", speed)
        for field in ("miles.size()", "miles[i].getStartDmi()", "miles[i].getEndDmi()"):
            self.assertIn(field, speed)
        routes = (SRC / "hnOutExcelManage.cpp").read_text("utf-8-sig")
        jump = routes.split("bool hnOutExcelManage::exportLMTCPJDJJLB_GZQT(", 1)[1].split("return true;", 1)[0]
        self.assertIn("scoreMile.getPBIScore()", jump)
        self.assertIn("nowExcelMile.getSpeed()", jump)
        all_data = (SRC / "hnRoadDataProcess.cpp").read_text("utf-8-sig")
        branch = all_data.split("void hnRoadDataProcess::slot_outAllResultDatas(", 1)[1]
        self.assertLess(branch.index("splitValue == 10"), branch.index("allMiles_10M.at(i)"))

    def test_lower_grades_do_not_request_extra_scores(self):
        source = (SRC / "hnOutExcelMileManage.cpp").read_text("gbk")
        load = source.split("bool hnOutExcelMileManage::handelRoadSplietVec", 1)[1]
        policy = load.split("writeIriValue(", 1)[0]
        high = policy.index("if (mile.RoadGrad <= 1)")
        self.assertIn("for (const hnOutExcelMile& mile : miles)", policy[:high])
        for metric in ("RUT", "JUMP", "SMTD"):
            self.assertIn("m_equipMentList." + metric + " = true", policy[high:])
        self.assertLess(policy.index("roadSnKcShowExcel"), policy.index("SMTD = true"))
        self.assertNotIn("MPD = true", policy)

    def test_unused_score_cells_are_blank_in_templates(self):
        folder = ROOT / "bin/Release-x64/报表模板/等级公路 JTG H20-2018"
        if not folder.exists():
            self.skipTest("Release templates not installed")
        for mode in ("人工模式", "自动化模式", "设计模式"):
            with ZipFile(folder / mode / "单项指标出表/路面综合评价等级记录表.xlsx") as book:
                sheet = ElementTree.fromstring(book.read("xl/worksheets/sheet1.xml"))
            cells = {c.get("r"): c for c in sheet.findall(".//{*}c")}
            for col in "IJKLMN":
                self.assertIsNone(cells[col + "3"].find("{*}v"))
                self.assertIsNone(cells[col + "3"].find("{*}f"))


if __name__ == "__main__":
    unittest.main()
