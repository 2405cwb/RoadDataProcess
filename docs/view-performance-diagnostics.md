# 视图性能诊断

打开二维/三维图片序列后自动启用，每个视图单独生成一份 JSON 报告；每 10 秒后台原子保存，切换内容时提交当前统计，销毁视图时保存最终统计。不修改工程数据库、图片或病害数据。完整报告路径显示在状态栏 FPS 提示中。

请分别连续滚动、连续绘制、列表上下键跳转、拖动进度条约 20 秒。为了容易区分，每个场景最好重新打开工程后单独测试，再关闭工程并等候 10 秒。提交对应的 2D 和 3D 报告。

`stages` 保存每段的次数、平均、最大及累计毫秒；`slow_events` 保留最近 80 个不低于 20 ms 的事件；`samples` 保留最近 120 次 FPS 和可见高清等待采样。初始化与浏览统计均会保留，可结合事件时间判断。

| 字段 | 含义 |
| --- | --- |
| gui_timer_lateness | 界面线程 100 ms 定时器的超期时间，包含事件循环占用与操作系统调度影响 |
| wheel_input_interval | 相邻滚轮事件间隔，不代表处理耗时；暂停后第一条会包含暂停时间 |
| wheel_handler / view_key_handler / drawing_mouse_release | 滚轮、视图键盘、鼠标绘制结束事件的同步处理 |
| scroll_debounce_delay | 最后一次滚动条变化到防抖处理，包含原有 15 ms 防抖 |
| scroll_dispatch / image_schedule | 滚动调度整体 / 影像请求调度 |
| view_link | 二维三维及街景联动，在二维报告汇总，只有三维时记到三维报告 |
| list_jump / list_selection | 主程序处理列表跳转与选中的同步部分，不包含列表自身处理和之后的异步回调 |
| list_key_navigation | 列表上下键整体同步处理，包含内部同步跳转与联动，不含异步居中回调 |
| scroll_to_next_paint / hd_ready_to_next_paint | 最后一次滚动条变化 / 可见高清就绪到下一次绘制完成；不是显示器端到端延迟 |
| mile_jump / disease_center / view_state_refresh | 里程定位、病害居中、状态刷新 |
| disease_refresh / disease_query | 病害刷新整体 / 范围查询与缓存访问 |
| disease_geometry / disease_graphics_create / material_marks | 病害轮廓与坐标计算、图元创建、材质标记刷新 |
| hd_queue | 高清任务排队 |
| hd_file_read | 普通文件打开及 QFile 读取调用耗时，不代表物理磁盘耗时 |
| hd_decode | 普通文件读图总耗时扣除上述读取调用；其他数据源不能拆分时为取图及解码合计 |
| hd_adjust | 亮度、对比度、锐化 |
| hd_gui_delivery | 后台完成到界面回调开始的等待 |
| image_callback / paint | 回调提交缓存与刷新请求 / 实际绘制 |

缩略图使用 `preview_` 前缀，未能独立测量的读取阶段省略。各阶段存在嵌套或并行，不能直接相加为总时间；FPS 是实际重绘频率，不是显示器刷新率，也不是端到端交互延迟。无缓存未命中就不会出现新的解码统计。
