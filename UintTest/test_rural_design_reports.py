from pathlib import Path
import json
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "hnRoadDataProcess"
GROUP = "单项指标出表"
RURAL = "低等级农村公路"


class RuralDesignReports(unittest.TestCase):
    def test_configured_reports_match_writer_dispatch(self):
        config = json.loads((SOURCE / "config/OutDataDesignSetting.json").read_text(encoding="utf-8"))
        reports = config[RURAL][GROUP]
        source = (SOURCE / "hnOutExcelManage.cpp").read_text(encoding="utf-8-sig")
        rural = source.split("void hnOutExcelManage::OutExcelManager(", 1)[1].split("case HnProjectEnums::RuralRoadlowLevel:", 1)[1]
        design = rural.split("case hnCommon::DESIGN:", 1)[1].split("break;", 1)[0]
        route = re.search(r"(\w+)\(excelDir,", design).group(1)
        implementation = source.split("void hnOutExcelManage::" + route + "(", 1)[1].split("\nvoid hnOutExcelManage::", 1)[0]
        cases = dict(re.findall(r"case\s+(\d+):[^\n]*\n(.*?)(?=\n\s*break;)", implementation, re.S))
        expected = {0: "exportIRIexcel", 2: "exportLMBHMJTJB_RECT",
                    4: "exportLMZHexcel", 5: "exportJSZKPDMXB", 6: "exportGPSExcel"}
        for index, writer in expected.items():
            with self.subTest(report=reports[index]["DisplayName"]):
                self.assertTrue(reports[index]["IsShow"])
                self.assertIn(writer + "(", cases.get(str(index), ""))
                self.assertEqual(reports[index]["ModelName"], reports[index]["DisplayName"] + ".xlsx")
        self.assertIn('QStringLiteral("低等级农村公路")', implementation)
        self.assertIn('QStringLiteral("设计模式")', implementation)
        pci_guard = implementation.split("switch (key)", 1)[0]
        self.assertRegex(pci_guard, r"if \(drawType == hnCommon::DESIGN && key == 1\)\s*\{\s*return;")
        self.assertTrue(reports[3]["DisplayName"].startswith("CPMS"))

    def test_pci_is_disabled_in_default_and_existing_config(self):
        config = json.loads((SOURCE / "config/OutDataDesignSetting.json").read_text(encoding="utf-8"))
        pci = config[RURAL][GROUP][1]
        self.assertFalse(pci["IsChecked"])
        self.assertFalse(pci["IsShow"])
        loader = (SOURCE / "ReportConfig.cpp").read_text(encoding="gbk")
        self.assertRegex(loader, r"RuralRoadlowLevel[^{}]+DESIGN[^{}]+report.index == 1\)\s*\{\s*report.isChecked = false;\s*report.isShow = false;")


if __name__ == "__main__":
    unittest.main()
