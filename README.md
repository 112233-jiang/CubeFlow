# CubeFlow · HoneyGUI 3×3 魔方

面向 HoneyGUI / HoneyDesigner 的 3×3 魔方交互演示（410 × 502，ARGB8888）。界面提供 **U、R、F、D、L、B、M、E、S** 九种转动、顺/逆时针切换、打乱、复原、步数统计；横向拖动可切换 4 个观察视角。转动时整个层以连续角度刚性旋转，而不是只显示一张固定中间帧。

## 实现

- 54 张贴纸保存在 `cf_st[54]` 中，每张带位置、法线、面内基向量和颜色。
- 每次动画采样由 CPU 在内存 ARGB8888 画布上投影、旋转、背面剔除、深度排序并栅格化；画布经 `gui_img_refresh_draw_data()` 交给一个 `gui_img` 显示。
- 魔方不使用任何 PNG 角色/中间帧精灵。资源目录仅保留界面字体，旧 `assets/rubik`、中间帧生成脚本和临时槽生成代码已移除。
- 详细实现、计时、触摸语义、ROM 实测与验证记录见 [2D魔方_设计方案.md](2D魔方_设计方案.md)。

## 生成、构建与运行

在 `D:/UI_designer/CubeFlow` 下：

```powershell
# 仅在修改界面布局后需要重新生成 HML
python scripts/gen_ui.py

# 由 HoneyDesigner 校验 HML、生成 UI/C 胶水代码并重打包 ROMFS
cd E:/BT_Project/HoneyDesigner
node scripts/generate-project.js D:/UI_designer/CubeFlow --json

# 必须单线程链接
cd D:/UI_designer/CubeFlow/build
scons -j1

# 启动本地仿真器及 inspect HTTP 服务；端口写入 build/hd_inspect.port
cd D:/UI_designer/CubeFlow
node scripts/run_sim.mjs
```

仿真器验证脚本通过 `scripts/sim_http.py` 的 `/tap`、`/drag`、`/screenshot` 与检查服务交互，例如：

```powershell
python scripts/sim_http.py tap cv_mv6_hit
python scripts/sim_http.py drag 205 190 251 190 300
python scripts/sim_http.py shot preview/check.png
```

## 主要文件

- `ui/CubeFlowMain.hml`：界面定义，由 `scripts/gen_ui.py` 生成。
- `src/user/CubeFlowMain_user.c`：渲染器、动画队列、九种转动、触摸视角与按钮逻辑。
- `src/user/CubeFlowMain_user.h`：HML 回调与生命周期函数声明。
- `scripts/gen_ui.py`：生成九转动按钮及操作区布局。
- `scripts/sim_http.py`：仿真器 inspect HTTP 客户端。
- `preview/`：独立参考模型和过程截图，不参与构建。
