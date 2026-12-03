# 十进制 UTC trigger 解析回归

运行 `build-tests.ps1 -SourceProject <工程路径>`。工程路径只读取 RoadImg/SYN/trigger.txt 和 gps.txt；全部输出位于自动清理的临时目录。

测试从生产源码提取 GetRoadGPSTime2Dmi / GetGPSMileMapping，链接生产 hnQtCommon，工程对象替身只提供目录、终点里程及桩号转换。本样本 Dmi2Mile.txt 为 0→0、1582→1582，测试按此映射验证。

包含样本 791 条触发、792 条 GPS 匹配（含 0 米外推点），UTC 微秒、十进制序号 10、两条记录、跨日、非法日期/微秒/里程、重复记录、失败保留已有映射及原 CDA 格式兼容性。

GPSTime2Dmi.txt 保留 HHmmss + 三位毫秒 + 三位微秒余数；GPS 插值使用微秒余数；GPS2Mile.txt 的时间字段仍按既有格式输出到毫秒。
