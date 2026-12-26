# Ploopy A+ Trackball Custom Firmware & VIA Configurator

为 **Ploopy A+ Trackball** 定制的 QMK 固件仓库与免上传 JSON 的专属 VIA 网页配置器：

* **专属免 JSON VIA 配置页（GitHub Pages）**：https://rainbowdashy.github.io/ploopy-aplus-custom/
* **自动编译的最新固件（`.uf2`）**：在仓库右侧 [Releases → Latest](https://github.com/RainbowDashy/ploopy-aplus-custom/releases/tag/latest) 直接下载

---

## 主要特性

1. **内置 Maccel 硬件鼠标加速 + VIA 实时滑动条**
   * 基于 `drashna/pointing_device_accel` 模块，并开启 `POINTING_DEVICE_ACCEL_VIA_ENABLE = yes`。
   * 连接后在 VIA 左侧菜单的 **Mouse acceleration** 中可直接开启/关闭并实时调节 4 个曲线参数（带数值输入框）。
   * 拖拽滚动（Drag Scroll）激活时自动暂停加速，保证滚屏线性顺手。
   * 新增自定义键码 **`Toggle Mouse Accel`（`Accel`）**，可随时一键开关加速（LED 闪 1 下 = 开，闪 2 下 = 关）。
2. **告别 `CUSTOM(64)`–`CUSTOM(71)` 乱码 & 内置跨平台快捷键码**
   * 将自定义功能键迁移至 `QK_KB_2..QK_KB_24`，在 VIA 里直接显示清晰名称（`Gesture`、`DragScl`、`DPI`、`LED Bri`、`Mirror`、`Accel`、`Scr ↑/↓/←/→`、`Desk ←/→`、`Tab ←/→/×`、`Undo`、`Redo`、`Zoom -/+/0` 等），其中关标签、撤销重做、缩放、切桌面等快捷键自动适配 Windows / Linux / macOS。
   * 首次从原厂或旧版固件刷入时自动迁移 EEPROM，无需手动清闪存；同时兼容旧键码。
3. **专属 GitHub Pages 配置页**
   * 自动将 [`via/aplus.json`](via/aplus.json) 内置进开源 VIA 前端，打开即识别，**无需开启 Design 标签页或手动上传 JSON**。
4. **自定义 DPI 档位、Layer 4 Drag Scroll 层、3×3 手势罗盘与双旋钮 VIA 自定义**
   * DPI 精简为 **`800 / 1600 / 2000`** 三档，默认 **`2000` DPI**；默认互换中键（`MS_BTN3`）与右键（`MS_BTN2`）位置。
   * **Layer 4（Drag Scroll 层）**：按住或切换 `DragScl` 时自动激活 Layer 4（保持当前基础层 LED 灯色不变），也支持在 VIA 中直接用 `MO(4)`、`TG(4)`、`LT(4, ...)` 双向联动激活；默认全部按键为透明键 `▽`，可在 VIA 中自由自定义 Drag Scroll 期间的其他实体键。
   * **所见即所得 3×3 方向罗盘 & 双旋钮槽位**：在 VIA 界面右侧直接显示 8 个手势方向（虚拟 Row 1），两个物理旋钮下方显示 4 个旋钮旋转槽位（虚拟 Row 2：`L↺`、`L↻`、`R↺`、`R↻`），均支持任意键盘键、组合快捷键、VIA 宏及自定义键码：
     ```text
       [ 左侧：8 个实体按键 ]       [ ↖ ] [ ↑ ] [ ↗ ]
                                    [ ← ]  (球) [ → ]
       [  左旋钮  ] [  右旋钮  ]    [ ↙ ] [ ↓ ] [ ↘ ]
       [ L↺ ][ L↻ ] [ R↺ ][ R↻ ]
     ```
   * **VIA 按层自定义物理旋钮 + 分层独立实时触发角度滑块**：
     * 旋钮槽位留空（`KC_NO`）时保持原厂高分辨率平滑滚轮（或 Control 层音量）；`▽` 透明键自动继承来源层的按键与步进角度；填入任意键码即进入按层自定义按键模式（支持按住旋钮点击防误触、停顿自动归零与反转清零）。
     * 在 VIA 左侧菜单 **Scroll wheels** 中可为 **Layer 0–7 分别独立**实时调节 **Per-layer trigger step angle（`15°–120°`，默认 `45°`）** 步进角度与 **LED blink on trigger** 过格闪灯反馈，不同层绑不同功能（如基础层调音量用小角度、其他层切标签页用大角度）互不干扰。
   * **Layer 3（Gesture Layer）**：单击 `Gesture` 键进入/退出（亮黄灯），左侧改实体按键、右侧直接对着罗盘改 8 个方向（默认：`↑/↓` = 机械分段滚轮上/下，`←/→` = 切虚拟桌面，四个斜向留空自动启用 90° 宽容角 **4 方向模式**；任一斜向绑定按键即自动切回 8 方向）。
   * **支持多套独立手势层**：Layer 5–7 若在右侧罗盘里配置了任意方向键，切到该层后也会自动成为一套独立手势层；罗盘全空则保持正常光标移动。
5. **macOS 滚轮与拖拽滚动专门优化**
   * Windows / Linux 保持原生 `1/120` 高分辨率平滑滚轮；macOS 按 Windows 1:1 等比例换算离散刻度（纵向旋钮 `480` = 12 格/圈、横向旋钮 `240` = 24 格/圈，保留余数不丢步、静置/反转自动归零；Drag Scroll `V = 36.0 / H = 120.0`，修复原厂在 macOS 上 120 倍过快与 `int8_t` 溢出反向问题）。
   * macOS 建议搭配 [Mos](https://mos.caldis.me/) 开启平滑滚动与独立滚轮方向。

---

## Maccel 滑动条数值对照表

VIA 滑动条的原始范围是 `0`–`60000`，线性映射到实际曲线参数（可在 [Desmos 交互曲线](https://www.desmos.com/calculator/k9vr0y2gev) 预览形状）：

| 参数 | 实际范围 | 默认值 | 对应 VIA 滑块值 | 说明 |
| :--- | :---: | :---: | :---: | :--- |
| **Takeoff** | `0.0` – `5.0` | `2.0` | `24000` | 起跳平滑度（越大起步越陡） |
| **Growth Rate** | `0.01` – `5.0` | `0.25` | `~2886` | 加速爬升斜率（越大越快达到满速） |
| **Offset** | `0.0` – `15.0` | `2.2` | `8800` | 延迟加速偏移（低速精准微调区宽度） |
| **Limit** | `0.0` – `1.0` | `0.2` | `12000` | 低速下限倍率（如 `0.2` 表示慢动时等效 `0.2 × DPI`） |

> 提示：使用固件级硬件加速时，建议在 Windows **设置 → 鼠标** 中关闭「提高指针精确度」，避免双重加速。

---

## 刷入固件方法（免拆壳）

1. 在 [Releases](https://github.com/RainbowDashy/ploopy-aplus-custom/releases/tag/latest) 下载最新的 `.uf2` 文件。
2. 拔掉 Ploopy A+ 的 USB 线。
3. **按住中左大键（右手模式鼠标左键）不放**，同时插回 USB 线。
4. 电脑会弹出一个 U 盘盘符（`RPI-RP2`），将 `.uf2` 文件直接拖入其中，几秒后设备自动重启生效。
5. 用 Chrome / Edge / Vivaldi 打开 https://rainbowdashy.github.io/ploopy-aplus-custom/ ，点击 **授权设备 +** 选择 **Ploopy A+ Trackball** 即可开始配置。

---

## 项目结构

* `firmware/keymaps/custom/` — 定制 QMK keymap（`config.h`、`keymap.c`、`keymap.json`、`rules.mk`）
* `firmware/patch-qmk-matrix.py` — 编译时为上游 Ploopy A+ 定义注入虚拟 Row 1（手势罗盘）、Row 2（双旋钮）与 `LAYOUT_compass`
* `via/aplus.json` — 完整 VIA v3 键盘定义（含 3×3 手势罗盘、双旋钮槽位、自定义键名、Maccel 与 Scroll wheels 菜单）
* `web/patch-via-app.mjs` — 构建时自动将 `via/aplus.json` 注入 `the-via/app` 并适配 GitHub Pages 子路径
* `.github/workflows/build-firmware.yml` — 自动编译 `.uf2` 并发布到 Releases
* `.github/workflows/deploy-via-pages.yml` — 自动构建并部署专属 VIA 配置页到 GitHub Pages
