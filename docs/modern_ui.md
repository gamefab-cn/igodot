# iGodot 现代 UI 系统使用指南（Wiki / GDScript & C#）

iGodot 在 C++ 引擎层内置了一套通用现代 UI 系统，融合 **Fluent 2 / macOS 原生桌面感** 与 **Material 3** 设计语言，100% 兼容 Godot 原生 `Theme`、`.tscn` 场景树编辑器、GDScript 与 C#，适用于桌面应用（Desktop App Edition）、游戏与小游戏。

> **架构概览**：
> - **主题与设计系统（`scene/theme/`）**：`UIDesignTokens`、`ModernTheme`、`UIStateStore`
> - **布局与路由容器（`scene/gui/`）**：`ConstrainedContainer`、`FlexContainer`、`VirtualListContainer`、`PageStackContainer`
> - **现代控件（`scene/gui/`）**：`SurfacePanel`、`SwitchButton`、`SegmentedControl`、`NavigationRail`、`BadgeLabel`、`DrawerContainer`、`ToastOverlay`、`CommandPalette`
> - **渲染增强（`scene/resources/`）**：`StyleBoxFlat` 原生线性渐变填充、`SurfacePanel` 圆角裁切

---

## 一、现代主题与设计令牌（`UIDesignTokens` / `ModernTheme`）

### 1.1 零代码全局启用

打开 **Project > Project Settings > GUI > Theme**，设置：
- `gui/theme/default_theme_style`：
  - `Classic`（默认经典主题，100% 向后兼容）
  - `Modern Fluent`（Windows 11 / Fluent 2 风格）
  - `Modern macOS`（macOS 原生桌面风格）
  - `Modern Material 3`（Material 3 Tonal Surface 风格）
  - `Modern Auto`（macOS 自动使用 `Modern macOS`，Windows/Linux 自动使用 `Modern Fluent`）

### 1.2 内置标准 `theme_type_variation`

原生控件直接设置 `theme_type_variation`（Inspector 或代码）即可切换现代样式变体：

| 原生控件 | 可用变体名 |
| :--- | :--- |
| `Button` | `PrimaryButton`、`SecondaryButton`、`TonalButton`、`GhostButton`、`DangerButton`、`IconButton` |
| `Label` | `TitleLarge`、`TitleMedium`、`Subtitle`、`Caption`、`MutedLabel` |
| `PanelContainer` | `CardPanel`、`ElevatedCard`、`SidebarPanel`、`ToolbarPanel` |
| `LineEdit` | `SearchEdit` |

### 1.3 代码创建与动态切换主题

#### GDScript
```gdscript
extends Control

var modern_theme: ModernTheme

func _ready() -> void:
	modern_theme = ModernTheme.create_preset(
		UIDesignTokens.STYLE_AUTO,
		UIDesignTokens.COLOR_MODE_AUTO,
		Color("#0078D4")
	)
	theme = modern_theme

	# 使用内置按钮变体
	var btn := Button.new()
	btn.text = "保存配置"
	btn.theme_type_variation = &"PrimaryButton"
	add_child(btn)

func switch_to_light_m3() -> void:
	# 修改任意 Token 会自动实时重建并刷新界面
	modern_theme.tokens.style_preset = UIDesignTokens.STYLE_MATERIAL3
	modern_theme.tokens.color_mode = UIDesignTokens.COLOR_MODE_LIGHT
	modern_theme.tokens.density = UIDesignTokens.DENSITY_COMPACT
	modern_theme.tokens.seed_color = Color("#6750A4")

func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_IN and modern_theme:
		modern_theme.sync_with_system()
```

#### C#
```csharp
using Godot;

public partial class ThemeDemo : Control
{
    private ModernTheme _modernTheme;

    public override void _Ready()
    {
        _modernTheme = ModernTheme.CreatePreset(
            UIDesignTokens.StylePreset.Auto,
            UIDesignTokens.ColorMode.Auto,
            new Color("#0078D4")
        );
        Theme = _modernTheme;

        var btn = new Button
        {
            Text = "保存配置",
            ThemeTypeVariation = "PrimaryButton"
        };
        AddChild(btn);
    }

    public void SwitchToLightM3()
    {
        _modernTheme.Tokens.StylePreset = UIDesignTokens.StylePreset.Material3;
        _modernTheme.Tokens.ColorMode = UIDesignTokens.ColorMode.Light;
        _modernTheme.Tokens.Density = UIDesignTokens.Density.Compact;
        _modernTheme.Tokens.SeedColor = new Color("#6750A4");
    }

    public override void _Notification(int what)
    {
        if (what == NotificationApplicationFocusIn && _modernTheme != null)
        {
            _modernTheme.SyncWithSystem();
        }
    }
}
```

---

## 二、现代布局容器

### 2.1 `ConstrainedContainer`（尺寸约束 + 内边距 + 对齐）

对标 Flutter `ConstrainedBox` + `Padding` + `Align`，常用于限制正文/弹窗最大宽度并居中。

#### GDScript
```gdscript
var box := ConstrainedContainer.new()
box.min_content_size = Vector2(320, 0)
box.max_content_size = Vector2(720, -1) # 最大宽 720px，高度不限
box.set_padding_all(24)
box.horizontal_alignment = ConstrainedContainer.ALIGNMENT_CENTER
box.vertical_alignment = ConstrainedContainer.ALIGNMENT_FILL
```

#### C#
```csharp
var box = new ConstrainedContainer
{
    MinContentSize = new Vector2(320, 0),
    MaxContentSize = new Vector2(720, -1),
    HorizontalAlignment = ConstrainedContainer.AlignmentMode.Center,
    VerticalAlignment = ConstrainedContainer.AlignmentMode.Fill
};
box.SetPaddingAll(24);
```

---

### 2.2 `FlexContainer`（Flexbox / Row / Column / Wrap）

支持主轴/副轴对齐、间距、自动折行及子控件 `SIZE_EXPAND` + `stretch_ratio` 弹性分配。

#### GDScript
```gdscript
var toolbar := FlexContainer.new()
toolbar.direction = FlexContainer.DIRECTION_ROW
toolbar.main_axis_alignment = FlexContainer.MAIN_AXIS_SPACE_BETWEEN
toolbar.cross_axis_alignment = FlexContainer.CROSS_AXIS_CENTER
toolbar.main_gap = 12

# 标签云自动折行
var tags := FlexContainer.new()
tags.direction = FlexContainer.DIRECTION_ROW
tags.wrap = true
tags.main_gap = 8
tags.cross_gap = 8
```

#### C#
```csharp
var toolbar = new FlexContainer
{
    Direction = FlexContainer.DirectionEnum.Row,
    MainAxisAlignment = FlexContainer.MainAxisAlignmentEnum.SpaceBetween,
    CrossAxisAlignment = FlexContainer.CrossAxisAlignmentEnum.Center,
    MainGap = 12
};

var tags = new FlexContainer
{
    Direction = FlexContainer.DirectionEnum.Row,
    Wrap = true,
    MainGap = 8,
    CrossGap = 8
};
```

---

### 2.3 `VirtualListContainer`（万级数据虚拟化列表与网格）

对标 Flutter `ListView.builder` / `GridView.builder`，仅实例化视口可见行 + `overscan` 节点并自动池化复用。

#### GDScript
```gdscript
var list := VirtualListContainer.new()
list.item_height = 44.0
list.columns = 1 # 设为 >= 2 即自动切换为虚拟网格
list.item_gap = 4
list.padding = 8
list.overscan = 2

list.item_factory = func() -> Control:
	var card := SurfacePanel.new()
	card.surface_variant = SurfacePanel.SURFACE_BASE
	card.set_padding_all(8)
	var lbl := Label.new()
	lbl.name = "Title"
	card.add_child(lbl)
	return card

list.item_binder = func(item: Control, index: int) -> void:
	(item.get_node("Title") as Label).text = "第 %d 条记录" % index

list.item_count = 10000
list.scroll_to_index(250)
```

#### C#
```csharp
var list = new VirtualListContainer
{
    ItemHeight = 44.0f,
    Columns = 1,
    ItemGap = 4,
    Padding = 8,
    Overscan = 2
};

list.ItemFactory = Callable.From(() =>
{
    var card = new SurfacePanel { SurfaceVariant = SurfacePanel.SurfaceVariantEnum.Base };
    card.SetPaddingAll(8);
    var lbl = new Label { Name = "Title" };
    card.AddChild(lbl);
    return card;
});

list.ItemBinder = Callable.From((Control item, int index) =>
{
    item.GetNode<Label>("Title").Text = $"第 {index} 条记录";
});

list.ItemCount = 10000;
list.ScrollToIndex(250);
```

---

### 2.4 `PageStackContainer`（页面路由栈）

对标 Flutter `Navigator`，支持 `push_page` / `pop_page` / `replace_page` / `pop_to_root` 及平滑转场动画。

#### GDScript
```gdscript
var router := PageStackContainer.new()
router.transition_type = PageStackContainer.TRANSITION_SLIDE_HORIZONTAL
router.transition_duration = 0.22
router.free_popped_pages = true

router.push_page(home_page)
router.push_page(detail_page)
if router.can_pop():
	router.pop_page()
```

#### C#
```csharp
var router = new PageStackContainer
{
    TransitionType = PageStackContainer.TransitionTypeEnum.SlideHorizontal,
    TransitionDuration = 0.22f,
    FreePoppedPages = true
};

router.PushPage(homePage);
router.PushPage(detailPage);
if (router.CanPop())
{
    router.PopPage();
}
```

---

## 三、现代桌面与通用控件

### 3.1 `SurfacePanel` + `StyleBoxFlat` 线性渐变与圆角裁切

#### GDScript
```gdscript
# 1. 带圆角裁切的卡片面板
var card := SurfacePanel.new()
card.surface_variant = SurfacePanel.SURFACE_ELEVATED
card.set_padding_all(16)
card.clip_rounded = true # 内部图片/横幅自动按圆角裁切

# 2. StyleBoxFlat 原生线性渐变（零额外 Draw Call）
var grad_box := StyleBoxFlat.new()
grad_box.bg_color = Color("#0078D4")
grad_box.bg_gradient_enabled = true
grad_box.bg_gradient_color_end = Color("#6750A4")
grad_box.bg_gradient_angle = 135.0
grad_box.set_corner_radius_all(12)
```

#### C#
```csharp
var card = new SurfacePanel
{
    SurfaceVariant = SurfacePanel.SurfaceVariantEnum.Elevated,
    ClipRounded = true
};
card.SetPaddingAll(16);

var gradBox = new StyleBoxFlat
{
    BgColor = new Color("#0078D4"),
    BgGradientEnabled = true,
    BgGradientColorEnd = new Color("#6750A4"),
    BgGradientAngle = 135.0f
};
gradBox.SetCornerRadiusAll(12);
```

---

### 3.2 `SwitchButton`（矢量动画滑动开关）与 `SegmentedControl`（分段选择器）

#### GDScript
```gdscript
var sw := SwitchButton.new()
sw.text = "启用深色模式"
sw.toggled.connect(func(on: bool) -> void:
	print("深色模式: ", on)
)

var seg := SegmentedControl.new()
seg.add_segment("日视图")
seg.add_segment("周视图")
seg.add_segment("月视图")
seg.segment_selected.connect(func(idx: int) -> void:
	print("当前视图: ", seg.get_segment_text(idx))
)
```

#### C#
```csharp
var sw = new SwitchButton { Text = "启用深色模式" };
sw.Toggled += (bool on) => GD.Print($"深色模式: {on}");

var seg = new SegmentedControl();
seg.AddSegment("日视图");
seg.AddSegment("周视图");
seg.AddSegment("月视图");
seg.SegmentSelected += (long idx) => GD.Print($"当前视图: {seg.GetSegmentText((int)idx)}");
```

---

### 3.3 `NavigationRail`（侧边导航栏）与 `BadgeLabel`（语义徽章/标签芯片）

#### GDScript
```gdscript
var rail := NavigationRail.new()
rail.expanded = true
rail.add_item("仪表盘")
rail.add_item("消息中心", null, "12")
rail.add_item("系统设置")
rail.item_selected.connect(func(idx: int) -> void:
	print("切换导航: ", rail.get_item_label(idx))
)

var tag := BadgeLabel.new()
tag.text = "v4.7.2-stable"
tag.variant = BadgeLabel.BADGE_SUCCESS
tag.closable = true
tag.closed.connect(tag.queue_free)
```

#### C#
```csharp
var rail = new NavigationRail { Expanded = true };
rail.AddItem("仪表盘");
rail.AddItem("消息中心", null, "12");
rail.AddItem("系统设置");
rail.ItemSelected += (long idx) => GD.Print($"切换导航: {rail.GetItemLabel((int)idx)}");

var tag = new BadgeLabel
{
    Text = "v4.7.2-stable",
    Variant = BadgeLabel.BadgeVariant.Success,
    Closable = true
};
tag.Closed += () => tag.QueueFree();
```

---

### 3.4 `DrawerContainer`（抽屉/底部弹窗）、`ToastOverlay`（轻提示）与 `CommandPalette`（Cmd+K 命令面板）

#### GDScript
```gdscript
# 1. 右侧滑出抽屉
var drawer := DrawerContainer.new()
drawer.side = DrawerContainer.DRAWER_RIGHT
drawer.drawer_size = 340.0
drawer.open_drawer()

# 2. Toast 轻提示浮层（挂载在根节点最上层）
var toasts := ToastOverlay.new()
toasts.toast_position = ToastOverlay.POSITION_TOP_RIGHT
toasts.show_toast("项目已成功导出", ToastOverlay.TOAST_SUCCESS, 3.0, "导出完成")

# 3. Cmd+K 命令面板
var palette := CommandPalette.new()
palette.register_command("file.save", "保存全部文件", "文件", "Ctrl+S", func() -> void:
	toasts.show_toast("已保存", ToastOverlay.TOAST_INFO)
)
palette.register_command("view.theme", "切换深浅色主题", "视图", "Ctrl+T", func() -> void:
	print("Toggle theme")
)
palette.open_palette()
```

#### C#
```csharp
// 1. 右侧滑出抽屉
var drawer = new DrawerContainer
{
    Side = DrawerContainer.DrawerSide.Right,
    DrawerSize = 340.0f
};
drawer.OpenDrawer();

// 2. Toast 轻提示浮层
var toasts = new ToastOverlay
{
    ToastPosition = ToastOverlay.ToastPositionEnum.TopRight
};
toasts.ShowToast("项目已成功导出", ToastOverlay.ToastLevel.Success, 3.0f, "导出完成");

// 3. Cmd+K 命令面板
var palette = new CommandPalette();
palette.RegisterCommand("file.save", "保存全部文件", "文件", "Ctrl+S",
    Callable.From(() => toasts.ShowToast("已保存", ToastOverlay.ToastLevel.Info)));
palette.RegisterCommand("view.theme", "切换深浅色主题", "视图", "Ctrl+T",
    Callable.From(() => GD.Print("Toggle theme")));
palette.OpenPalette();
```

---

## 四、轻量响应式状态容器（`UIStateStore`）

支持将状态直接绑定到任意 `Control` 属性（节点释放自动清理）、定义依赖自动重算的计算属性，以及批量更新合并通知。

#### GDScript
```gdscript
var store := UIStateStore.new()

# 属性直接绑定
store.bind_property(&"title", title_label, "text")
store.bind_property(&"dark_mode", dark_switch, "button_pressed")

# 计算属性（依赖变化自动更新）
store.define_computed(&"summary", PackedStringArray(["count"]), func(s: UIStateStore) -> String:
	return "共 %d 条任务" % s.get_state(&"count", 0)
)
store.bind_property(&"summary", summary_label, "text")

# 批量写入（仅在 end_batch 时统一派发）
store.begin_batch()
store.set_state(&"title", "iGodot 工作台")
store.set_state(&"count", 42)
store.set_state(&"dark_mode", true)
store.end_batch()
```

#### C#
```csharp
var store = new UIStateStore();

store.BindProperty("title", titleLabel, new NodePath("text"));
store.BindProperty("dark_mode", darkSwitch, new NodePath("button_pressed"));

store.DefineComputed("summary", new[] { "count" }, Callable.From((UIStateStore s) =>
{
    int count = s.GetState("count", 0).AsInt32();
    return $"共 {count} 条任务";
}));
store.BindProperty("summary", summaryLabel, new NodePath("text"));

store.BeginBatch();
store.SetState("title", "iGodot 工作台");
store.SetState("count", 42);
store.SetState("dark_mode", true);
store.EndBatch();
```

---

## 五、完整桌面应用骨架案例（侧边栏 + 路由栈 + 虚拟列表 + 抽屉 + Toast + Cmd+K）

#### GDScript
```gdscript
extends Control

var store := UIStateStore.new()
var modern_theme: ModernTheme
var router: PageStackContainer
var drawer: DrawerContainer
var toasts: ToastOverlay
var palette: CommandPalette

func _ready() -> void:
	modern_theme = ModernTheme.create_preset(UIDesignTokens.STYLE_AUTO, UIDesignTokens.COLOR_MODE_AUTO)
	theme = modern_theme

	var root_flex := FlexContainer.new()
	root_flex.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	root_flex.direction = FlexContainer.DIRECTION_ROW
	root_flex.main_gap = 0
	add_child(root_flex)

	var rail := NavigationRail.new()
	rail.expanded = true
	rail.add_item("概览")
	rail.add_item("数据列表", null, "99+")
	root_flex.add_child(rail)

	router = PageStackContainer.new()
	router.size_flags_horizontal = SIZE_EXPAND_FILL
	router.size_flags_vertical = SIZE_EXPAND_FILL
	root_flex.add_child(router)

	var home := SurfacePanel.new()
	home.surface_variant = SurfacePanel.SURFACE_CANVAS
	var title := Label.new()
	title.theme_type_variation = &"TitleLarge"
	home.add_child(title)
	store.bind_property(&"page_title", title, "text")
	store.set_state(&"page_title", "欢迎使用 iGodot Modern UI")
	router.push_page(home)

	drawer = DrawerContainer.new()
	drawer.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	drawer.side = DrawerContainer.DRAWER_RIGHT
	add_child(drawer)

	toasts = ToastOverlay.new()
	toasts.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	add_child(toasts)

	palette = CommandPalette.new()
	palette.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	palette.register_command("drawer.open", "打开右侧详情抽屉", "界面", "Ctrl+D", drawer.open_drawer)
	palette.register_command("toast.hi", "显示测试通知", "调试", "", func(): toasts.show_toast("Hello iGodot!", ToastOverlay.TOAST_SUCCESS))
	add_child(palette)

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and event.keycode == KEY_K and (event.ctrl_pressed or event.meta_pressed):
		palette.toggle_palette()
		get_viewport().set_input_as_handled()
```

#### C#
```csharp
using Godot;

public partial class ModernAppShell : Control
{
    private readonly UIStateStore _store = new();
    private ModernTheme _modernTheme;
    private PageStackContainer _router;
    private DrawerContainer _drawer;
    private ToastOverlay _toasts;
    private CommandPalette _palette;

    public override void _Ready()
    {
        _modernTheme = ModernTheme.CreatePreset(UIDesignTokens.StylePreset.Auto, UIDesignTokens.ColorMode.Auto);
        Theme = _modernTheme;

        var rootFlex = new FlexContainer
        {
            Direction = FlexContainer.DirectionEnum.Row,
            MainGap = 0
        };
        rootFlex.SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);
        AddChild(rootFlex);

        var rail = new NavigationRail { Expanded = true };
        rail.AddItem("概览");
        rail.AddItem("数据列表", null, "99+");
        rootFlex.AddChild(rail);

        _router = new PageStackContainer
        {
            SizeFlagsHorizontal = SizeFlags.ExpandFill,
            SizeFlagsVertical = SizeFlags.ExpandFill
        };
        rootFlex.AddChild(_router);

        var home = new SurfacePanel { SurfaceVariant = SurfacePanel.SurfaceVariantEnum.Canvas };
        var title = new Label { ThemeTypeVariation = "TitleLarge" };
        home.AddChild(title);
        _store.BindProperty("page_title", title, new NodePath("text"));
        _store.SetState("page_title", "欢迎使用 iGodot Modern UI");
        _router.PushPage(home);

        _drawer = new DrawerContainer { Side = DrawerContainer.DrawerSide.Right };
        _drawer.SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);
        AddChild(_drawer);

        _toasts = new ToastOverlay();
        _toasts.SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);
        AddChild(_toasts);

        _palette = new CommandPalette();
        _palette.SetAnchorsAndOffsetsPreset(LayoutPreset.FullRect);
        _palette.RegisterCommand("drawer.open", "打开右侧详情抽屉", "界面", "Ctrl+D", Callable.From(_drawer.OpenDrawer));
        _palette.RegisterCommand("toast.hi", "显示测试通知", "调试", "",
            Callable.From(() => _toasts.ShowToast("Hello iGodot!", ToastOverlay.ToastLevel.Success)));
        AddChild(_palette);
    }

    public override void _UnhandledInput(InputEvent @event)
    {
        if (@event is InputEventKey key && key.Pressed && key.Keycode == Key.K && (key.CtrlPressed || key.MetaPressed))
        {
            _palette.TogglePalette();
            GetViewport().SetInputAsHandled();
        }
    }
}
```

---

## 六、iOS 风格流体动画系统（`UISpring` & `UIAnimator`）

iGodot 内置了对标 **iOS Core Animation / SwiftUI Spring / Fluid Interfaces** 的物理弹簧动画引擎：
- **`UISpring`**：闭式解析解阻尼弹簧（支持 `response` 响应周期 + `damping_ratio` 阻尼比，内置 `PRESET_SMOOTH` / `PRESET_SNAPPY` / `PRESET_BOUNCY` / `PRESET_GENTLE`），并提供 `project_deceleration()` 惯性落点预测与 `rubber_band()` 橡皮筋拉伸公式。
- **`UIAnimator`（全局单例）**：无需挂载节点即可直接调用；同对象同属性再次调用时自动 **可打断速度继承（Interruptible Retargeting）**，动画收敛后自动停止 tick（空闲 0% CPU 占用）。
- `SwitchButton`、`SegmentedControl`、`DrawerContainer`、`PageStackContainer` 内部均已升级为 `UISpring` 物理弹簧驱动。

### 6.1 GDScript 使用案例

```gdscript
# 1. 可打断弹簧动画（支持 float / Vector2 / Color / Rect2，反复调用自动继承速度）
UIAnimator.spring_to_preset(card, "position", Vector2(240, 80), UISpring.PRESET_SNAPPY)

# 2. 自定义弹簧参数 + 手势松手初速度
var custom_spring := UISpring.new(0.32, 0.78)
UIAnimator.spring_to(card, "position:x", 0.0, custom_spring, gesture_velocity_x, func() -> void:
	print("动画完成")
)

# 3. iOS 标准贝塞尔曲线缓动
UIAnimator.ease_to(panel, "modulate:a", 0.0, 0.25)

# 4. 开箱即用的 iOS 微交互
button.button_down.connect(func(): UIAnimator.press_scale(button, true, 0.94))
button.button_up.connect(func(): UIAnimator.press_scale(button, false))
UIAnimator.pop_in(dialog_card)             # 居中弹性弹出
UIAnimator.shake(password_input, 16.0)     # 密码错误水平弹簧抖动
UIAnimator.animate_from_rect(detail_card, source_thumb.get_global_rect()) # 共享元素过渡

# 5. iOS 手势惯性落点预测 & 橡皮筋越界阻尼
var predicted_dx := UISpring.project_deceleration(drag_velocity_x, 0.998)
var stretched := UISpring.rubber_band(overscroll_offset, viewport_height, 0.55)
```

### 6.2 C# 使用案例

```csharp
// 1. 可打断弹簧动画（同属性反复调用自动继承当前速度无缝转向）
UIAnimator.Singleton.SpringToPreset(card, new NodePath("position"), new Vector2(240, 80), UISpring.Preset.Snappy);

// 2. 自定义弹簧参数 + 初速度 + 完成回调
var customSpring = new UISpring { Response = 0.32f, DampingRatio = 0.78f };
UIAnimator.Singleton.SpringTo(card, new NodePath("position:x"), 0.0f, customSpring, gestureVelocityX,
    Callable.From(() => GD.Print("动画完成")));

// 3. iOS 标准贝塞尔曲线缓动
UIAnimator.Singleton.EaseTo(panel, new NodePath("modulate:a"), 0.0f, 0.25f);

// 4. iOS 高频微交互
button.ButtonDown += () => UIAnimator.Singleton.PressScale(button, true, 0.94f);
button.ButtonUp += () => UIAnimator.Singleton.PressScale(button, false);
UIAnimator.Singleton.PopIn(dialogCard);
UIAnimator.Singleton.Shake(passwordInput, 16.0f);
UIAnimator.Singleton.AnimateFromRect(detailCard, sourceThumb.GetGlobalRect());

// 5. 惯性落点预测 & 橡皮筋拉伸
float predictedDx = UISpring.ProjectDeceleration(dragVelocityX, 0.998f);
float stretched = UISpring.RubberBand(overscrollOffset, viewportHeight, 0.55f);
```
