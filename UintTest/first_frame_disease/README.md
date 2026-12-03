# 首帧小框病害回归验证

运行 `./build-tests.ps1`，使用 VS2015、Qt 5.8 和 Release x64 的正式数据库模块。

覆盖零里程首帧、跨帧范围、空几何、无效比例、负里程、错误绘制模式与越界像素。

可用 `./build-tests.ps1 -DatabaseCopy <数据库副本路径>` 验证本次武汉江夏项目数据。副本应包含原始的 DisJL、DisKZLF 记录；测试要求只读回 DisKZLF 的 ID=2，范围为 0.001–4 米，且原始 DmiDown/DmiUp 保持为零。已有 `.build/input.db` 时默认复用该副本。输入数据库不随测试代码保存。
