# iGodot 现代 UI 系统开发指南（Modern UI）

iGodot 内置了一套通用、原生 C++ 实现的现代 UI 系统，融合 **Fluent 2 / macOS 原生桌面感** 与 **Material 3** 设计语言，100% 兼容 Godot 原生 `Theme`、`.tscn` 可视化场景树与全平台导出（桌面应用、游戏、小游戏）。

---

## 1. 现代设计系统与主题生成器

### 1.1 全局一键启用（Project Settings）

在 **Project > Project Settings > GUI > Theme** 中设置：

- `gui/theme/default_theme_style`：
  - `Classic`（默认，保持经典样式 100% 向后兼容）
  - `Modern Fluent`（Windows 11 / Fluent 2 桌面风格）
  - `Modern macOS`（macOS 原生桌面风格）
  - `Modern Material 3`（Material 3 Tonal Surface 风格）
  - `Modern Auto`（macOS 自动使用 `Modern macOS`，Windows/Linux 自动使用 `Modern Fluent`）

### 1.2 代码动态创建与主题切换（`UIDesignTokens` + `ModernTheme`）

```gdscript
var modern := ModernTheme.create_preset(
	UIDesignTokens.STYLE_AUTO,
	UIDesignTokens.COLOR_MODE_AUTO,
	Color("#0078D4")
)
theme = modern

# 动态切换深浅色、风格预设、密度或种子色（自动实时刷新全部控件）
modern.tokens.color_mode = UIDesignTokens.COLOR_MODE_LIGHT
modern.tokens.style_preset = UIDesignTokens.STYLE_MATERIAL3
modern.tokens.density = UIDesignTokens.DENSITY_COMPACT
modern.tokens.seed_color = Color("#6750A4")

# 应用重新获得焦点时同步操作系统深浅色与强调色
modern.sync_with_system()
```

### 1.3 内置标准 `theme_type_variation`

无需额外编写样式，直接给原生控件设置 `theme_type_variation` 即可获得现代变体：

| 基础控件 | 可用变体 |
| :--- | :--- |
| `Button` | `PrimaryButton`、`SecondaryButton`、`TonalButton`、`GhostButton`、`DangerButton`、`IconButton` |
| `Label` | `TitleLarge`、`TitleMedium`、`Subtitle`、`Caption`、`MutedLabel` |
| `PanelContainer` | `CardPanel`、`ElevatedCard`、`SidebarPanel`、`ToolbarPanel` |
| `LineEdit` | `SearchEdit` |

---

## 2. 现代布局容器（`scene/gui/`）

### 2.1 `ConstrainedContainer`（尺寸约束 + 内边距 + 对齐）
解决 Godot 缺少 `max_width / max_height` 及多层容器嵌套的问题：

```gdscript
var box := ConstrainedContainer.new()
box.max_content_size = Vector2(720, -1) # 最大宽度 720px，高度不限
box.set_padding_all(24)
box.horizontal_alignment = ConstrainedContainer.ALIGNMENT_CENTER
```

### 2.2 `FlexContainer`（Flexbox / Row / Column / Wrap）
支持 `DIRECTION_ROW` / `DIRECTION_COLUMN`、`Start` / `Center` / `End` / `SpaceBetween` / `SpaceAround` / `SpaceEvenly`、`main_gap` / `cross_gap`、自动折行 `wrap` 以及子控件 `SIZE_EXPAND` + `stretch_ratio` 弹性分配。

### 2.3 `VirtualListContainer`（万级数据虚拟化列表与网格）
仅创建视口可见行 + `overscan` 节点并自动复用，支持单列列表与多列网格：

```gdscript
var list := VirtualListContainer.new()
list.item_height = 44
list.columns = 1
list.item_factory = func() -> Control:
	return Label.new()
list.item_binder = func(item: Control, index: int) -> void:
	(item as Label).text = "第 %d 项" % index
list.item_count = 10000
```

### 2.4 `PageStackContainer`（页面路由栈）
对标 Flutter `Navigator`，支持 `push_page`、`pop_page`、`replace_page`、`pop_to_root` 及淡入淡出、水平/垂直滑动转场动画。

---

## 3. 现代桌面与通用控件（`scene/gui/`）

| 控件类 | 核心能力 |
| :--- | :--- |
| `SurfacePanel` | 5 级表面变体（`Canvas` / `Base` / `Elevated` / `Outlined` / `Tonal`）、内置 `padding`、`clip_rounded` 圆角裁切子控件 |
| `SwitchButton` | 纯矢量抗锯齿滑动开关、平滑切换动画（空闲零 CPU）、焦点环与 RTL |
| `SegmentedControl` | 分段选择器，支持单选滑块动画、多选模式、图标+文本、等宽与键盘导航 |
| `NavigationRail` | 可折叠侧边导航栏、Fluent 左侧强调指示条、未读角标与键盘上下导航 |
| `BadgeLabel` | 7 种语义色徽章与可关闭标签芯片（`closable` + `closed` 信号） |
| `DrawerContainer` | 四边滑出抽屉/底部弹窗、遮罩层点击与 `Esc` 关闭、平滑缓动 |
| `ToastOverlay` | 堆叠式轻提示浮层、4 种状态色条、淡入淡出滑移与自动消失 |
| `CommandPalette` | `Cmd+K` 风格命令面板，支持模糊子序列评分检索、分类/快捷键显示与全键盘操作 |

---

## 4. 轻量响应式状态容器（`UIStateStore`）

```gdscript
var store := UIStateStore.new()

# 1. 直接将状态键绑定到任意控件属性（节点释放时自动解绑）
store.bind_property(&"title", title_label, "text")
store.bind_property(&"dark_mode", dark_switch, "button_pressed")

# 2. 定义计算属性（依赖更新时自动重新推导）
store.define_computed(&"summary", PackedStringArray(["count"]), func(s: UIStateStore) -> String:
	return "共 %d 项" % s.get_state(&"count", 0)
)
store.bind_property(&"summary", summary_label, "text")

# 3. 批量更新合并通知
store.begin_batch()
store.set_state(&"title", "工作台")
store.set_state(&"count", 42)
store.end_batch()
```

---

## 5. 渲染增强：`StyleBoxFlat` 线性渐变与圆角裁切

- **`StyleBoxFlat` 原生线性渐变**：开启 `bg_gradient_enabled = true`，设置 `bg_color`（起色）、`bg_gradient_color_end`（终色）与 `bg_gradient_angle`（角度 `0..360°`），直接在顶点色层插值，零额外 Draw Call、全后端通用。
- **`SurfacePanel` 圆角裁切**：开启 `clip_rounded = true` 即可将内部图片/横幅等子控件干净裁切到圆角卡片边界内。
