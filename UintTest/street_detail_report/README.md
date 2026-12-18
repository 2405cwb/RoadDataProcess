# 景观病害明细和照片导出验证

在 VS2015 / Qt 5.8 的 Release x64 配置下先执行主工程的 `ClCompile`，再运行：

```powershell
./UintTest/street_detail_report/run-tests.ps1 <测试工程副本绝对路径>
```

使用 `_codex_build_verify` 下的可弃等级公路 2018 二维工程副本，副本应含左侧景观原图，以及可用的沿线设施、路基病害字典。测试向副本成果库写入六条夹具记录，然后回读实际的 XLSX 和 JPG，检查分类、计量、同图多框、点选与框选混合、纯点选同图多条、缺图留行、多范围筛选和重复导出不覆盖。生成的成果留在 `_codex_build_verify/street-detail-report/run-*` 中。
