# CubeFlow · HoneyGUI 3×3 魔方

面向 HoneyGUI / HoneyDesigner 的 3×3 魔方交互演示，界面分辨率 410 × 502，像素格式 ARGB8888。

![CubeFlow 界面](preview/final_rest.png)

## 功能

- 支持 **U、R、F、D、L、B** 六个外层转动，以及 **M、E、S** 三个中间层转动。
- 可切换顺时针 / 逆时针；转动方向由按钮切换。
- 支持打乱（14 步，不计步数）、复原、步数统计。
- 可直接点击当前可见的顶面或侧面执行转动。
- 在魔方区域左右拖动可切换 4 个观察视角。
- 使用 CPU 实时栅格化，转动时整层按连续角度旋转，动画时长 240 ms，打乱 120 ms。

## 实现方式

- 54 张贴纸保存在 `cf_st[54]` 中，每张记录位置、法线、面内基向量和颜色。
- 每帧由 CPU 完成投影、旋转、背面剔除、深度排序和像素着色，写入 290 × 290 的 ARGB8888 内存画布，再交给一个 `gui_img` 显示。
- 魔方本身不使用贴纸 PNG、固定槽位或预烘焙中间帧；界面资源只包含字体。
- 详细实现、触摸语义、验证截图记录见 [2D魔方_设计方案.md](2D魔方_设计方案.md)。

## 目录结构

```text
CubeFlow/
├─ assets/                 界面字体和资源配置
├─ preview/                参考模型、验证脚本和过程截图（不参与构建）
├─ scripts/
│  ├─ gen_ui.py            生成界面 HML
│  ├─ run_sim.mjs          启动本地仿真器
│  └─ sim_http.py          仿真器 inspect HTTP 客户端
├─ src/
│  ├─ user/                魔方渲染器、动画、交互逻辑
│  ├─ ui/                  HoneyDesigner 生成的界面代码
│  ├─ callbacks/           界面回调
│  └─ generated/           自动生成的绑定代码
├─ ui/CubeFlowMain.hml     界面定义
├─ project.json            HoneyDesigner 工程配置
├─ CMakeLists.txt
└─ README.md
```

## 构建与运行

需要本机已安装 HoneyGUI SDK 和 HoneyDesigner；本仓库不包含 SDK、工具链和 `build/` 编译产物。

```powershell
# 1. 如修改了界面布局，先重新生成 HML
python scripts/gen_ui.py

# 2. 用 HoneyDesigner 生成工程代码并重打包资源
node <HoneyDesigner>/scripts/generate-project.js <CubeFlow路径> --json

# 3. 编译（HoneyGUI 本地仿真器要求单线程链接）
cd build
scons -j1

# 4. 启动仿真器及 inspect HTTP 服务
cd ..
node scripts/run_sim.mjs
```

仿真器运行时，可以通过脚本发送点击、拖动和截图指令：

```powershell
python scripts/sim_http.py tap cv_mv0_hit
python scripts/sim_http.py drag 205 190 251 190 300
python scripts/sim_http.py shot preview/check.png
```

## 状态

本项目为交互演示；已验证 9 种转动、顺逆时针、打乱、复原、步数统计、可见面点击和 4 个视角切换。尚未实现手势切层、缩放自适应和俯仰视角。
