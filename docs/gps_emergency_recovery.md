# GPS 时间错位应急恢复

原 GPS 桩号批量匹配窗口保留单一入口。正常匹配优先；仅触发时间与 GPS 时间完全分离且间隔超过10秒时生成候选。普通长度异常不直接套用估算。

本批次全部检测完成后集中提示一次，列出工程数量和名称，默认否。明确告知定位存在估算误差、需核对图像与轨迹，并联系售后检查设备授时模块。拒绝或取消不执行恢复，授权不跨批次保存。

应急算法拟合一个固定时间偏移，不假设整段匀速，不缩放 GPS 路程或编码器。记录不足、时间倒退、GPS缺测超过5秒、跳点、两套路程相差超过10%、候选不唯一或残差过大时拒绝恢复。先用最多128个样本搜索，再用全段检查。搜索步长不等于实际定位精度。

首次检测的临时成果按原有事务恢复。确认后检查 GPS/trigger 哈希和原成果状态，重新备份，再生成校正后的 GPSTime2Dmi.txt 和 GPS2Mile.txt。原始 trigger/gps 不改；只在 SYN 不存在时读取旧 SYN_ERROR，不改名。写入或验证失败恢复原结果。旧 HighGps2Mile.txt 先备份后移除，不能让估算成果冒充高精度成果。

成果列表和详情标记“应急估算”，GenerateGPSMessage.txt 保留偏移、残差、备份及售后提示。最终还需要用户核对图像地物和轨迹。

hnGpsEmergencyRecoveryTool 为独立算法；hnGpsMatchingDialog 管理批次确认；hnRoadDataProcess 复用原备份/取消/回退事务。新增源文件保持 UTF-8 BOM，兼容 Qt5.8 / VS2015。

测试：UintTest/gps_emergency/build-tests.ps1 -SourceProject <泥池村工程目录>。生产解析方法及备份实现直接提取测试，所有成果写入临时目录，不修改客户文件。原有 UintTest/decimal_trigger 测试保留，并增加新算法链接依赖。
