# 开发日志（DEVLOG）

> 这里记录**已经发生的事实**：做了什么、为什么这么做、怎么验证的、留下什么坑。
>
> 计划、模块顺序、验收标准在会话工作区 `D:\Vibe coding\computer graphic\pbl\plan\PLAN.md`，不要写到这里。
>
> 本日志属于交付仓库 `D:\PBL`；计划属于教学工作区，两者分开存放。
>
> 每次开发结束追加一节，不要回头改历史。写清日期、目标、修改、验证结果、决策和下一步。

## 记录模板

```markdown
## YYYY-MM-DD 标题

**目标：** 这次要解决什么。

**改动：**
- `路径/文件`：做了什么。

**验证：**
- 命令：`...`
- 结果：通过 / 失败原因。

**决策：**
- 为什么选 A 不选 B。

**遗留 / 下一步：**
- 还没解决的问题。
```

---

## 2026-12-19 项目初始化与构建环境

**目标：** 从空目录建立可编译、可推送的 C++ 项目骨架。

**改动：**
- 建立 `D:\PBL`，初始化 Git，远程 `https://github.com/ZiYuan258/mini-showroom`。
- 加入 `CMakeLists.txt`、`CMakePresets.json`（debug/release，Ninja）、`.gitignore`、`.gitattributes`、`.editorconfig`、`.vscode/`。
- 加入最小 `src/main.cpp`。
- 完善 `README.md`：项目目标、技术方案、目录结构、构建运行、协作约定。

**验证：**
- `cmake --preset debug` + `cmake --build --preset debug` 通过。
- 运行输出 `mini-showroom bootstrap OK`，退出码 0。

**决策：**
- 工具链用本机已有 MinGW-w64 GCC 16.2 + CMake + Ninja，不额外装 Visual Studio。
- 仓库根放在 `D:\PBL`，父目录的课程资料不进版本库。
- C++20；若以后要兼容更老的验收机，再降 C++17。

**遗留：** 窗口还没接。

---

## 2026-12-19 接入 freeglut 窗口

**目标：** 按任务书的 OpenGL/GLUT 路线跑出第一个窗口。

**改动：**
- 将 freeglut 3.8.0 官方源码放入 `third_party/freeglut/`，用 `third_party/CMakeLists.txt` 构建静态库 `freeglut_static`。
- `CMakeLists.txt` 链接 `freeglut_static` 与 `OpenGL::GL`。
- `src/main.cpp` 改为 freeglut 窗口：960×540，深蓝清屏，Esc 退出。

**验证：**
- 构建通过；实际运行弹出窗口，标题 `Mini 3D Showroom - Phase 1`，Esc 正常退出，退出码 0。

**决策：**
- 放弃最初考虑的 GLFW：任务书点名 OpenGL/GLUT，freeglut 是 GLUT 的开源实现，接口一致。
- 用静态库，不生成 DLL，避免运行时拷贝依赖。
- 课程资料里自带的 32 位 `GLUT.DLL`/`glut.lib` 与 64 位 MinGW 不匹配，未采用。
- freeglut 源码只用 CMake 构建，不参与任何三维渲染计算。

**遗留：** `stb_image` 尚未接入；窗口只清屏，没有显示 CPU 帧缓冲。

---

## 2026-12-19 素材准备：历史文物博物馆

**目标：** 为 9 个展位准备 CC0 模型与场景纹理，并保留自带基色贴图。

**改动：**
- 新增 `tools/gltf_to_obj.py`：把 Poly Haven 的 glTF 2.0 转成 OBJ + MTL + 贴图目录。
- 新增 `assets/models/`：9 件展品（1 中央大件 + 展台四周 4 件 + 四角 4 件），每件带 `*_textures/` 基色贴图。
- 新增 `assets/textures/`：地板 `floor_marble_tiles.jpg`、墙面 `wall_stone_slates.jpg`。
- 新增 `assets/README.md`：来源、作者、面数、许可、UV 与透明材质说明。

**验证：**
- 9 件 OBJ 均为三角面，索引无越界，带 `vn` 与 `vt`。
- 材质分组与 MTL `map_Kd` 指向的贴图文件全部存在。
- UV 全部落在 [0,1]。
- 用临时软件光栅器逐件渲染预览，确认贴图方向与花纹正确，未出现上下颠倒。
- 合计 63,570 三角面；素材约 23.5 MB。

**决策：**
- 全部素材来自 Poly Haven（CC0），不使用需要账号或格式转换链路更长的博物馆扫描。
- OBJ 的 `vt` 统一转成 OBJ/OpenGL 约定（`v' = 1 - v_gltf`），渲染器采样时不要再翻第二次。
- 油灯的玻璃与火焰在原 glTF 中是 BLEND；把独立的 `*_alpha_2k.png` 的 **L 通道**合成进 RGBA PNG，保留透明。
- 保留多材质分组（油灯 3 组），避免整模型套一张贴图导致材质趋同。

**遗留：**
- `stb_image` 尚未接入，贴图还没有被运行时读取。
- `horse_statue_01` 因 morph target 未采用（转换脚本会明确报错）。

---

## 2026-12-20 文档结构调整与开发基线

**目标：** 把“计划”和“日志”分开，固定当前可运行基线，准备开始写图形代码。

**改动：**
- 实施路线图 `2026-12-19-showroom-roadmap.md` 初稿先写在交付仓库的 `docs/plans/`，当天按用户澄清迁出：最终放在教学工作区 `pbl\plan\PLAN.md`，不进入 `D:\PBL` 仓库。
- 新增 DEVLOG.md（最初建在教学工作区 `docs/`，随后按下一节说明迁到交付仓库）。
- 交付仓库 `D:\PBL\docs\` 清空后移除；`README.md` 的目录树恢复为交付文档说明，不再引用 PLAN 或 DEVLOG。

**验证：**
- 交付仓库 `D:\PBL` 仅 `README.md` 有改动，`src/`、素材、构建配置均未动。
- 当前基线：`cmake --preset debug` 与构建通过，运行 `showroom.exe` 打开深蓝窗口，Esc 退出码 0。
- 尚未有单元测试目标，`unit_tests` 从 M1 开始建立。

**决策：**
- 用户说的“工作区”是会话工作区 `D:\Vibe coding\computer graphic`（含 `lessons/`、`pbl/`、`learning-records/`），不是交付仓库 `D:\PBL`。计划放工作区根目录，日志放工作区 `docs/`；两者都不进交付仓库，避免污染验收工程包。
- 开发日志只追加，不改写历史；每个模块完成后补一条。

**遗留 / 下一步：**
- 按 PLAN.md 的 M1 开始：`Vec2/Vec3/Vec4/Mat4`、`tests/unit_tests.cpp`、`showroom_core` 静态库。

---

## 2026-12-20 文档落位修正

**目标：** 按用户澄清修正 PLAN 和 DEVLOG 的存放位置。

**改动：**
- `PLAN.md` 从会话工作区根目录移到 `D:\Vibe coding\computer graphic\pbl\plan\PLAN.md`。
- `DEVLOG.md` 从会话工作区 `docs\` 移到交付仓库 `D:\PBL\docs\DEVLOG.md`。
- 删除会话工作区里已经空掉的 `docs\` 目录。
- 同步两个文件的头部路径说明；`README.md` 的目录树恢复 `docs/DEVLOG.md`。

**验证：**
- `D:\PBL\docs\DEVLOG.md` 存在；`D:\Vibe coding\computer graphic\pbl\plan\PLAN.md` 存在。
- 交付仓库 `src/`、`assets/`、`CMakeLists.txt` 未改动。
- 上一节“文档结构调整与开发基线”中写的落位是当时的中间状态，以本节为准。

**决策：**
- 计划放教学工作区 `pbl/plan/`，不污染交付工程包。
- 开发日志是项目过程材料，放交付仓库 `docs/`，和最终架构说明、按键说明放在一起。

**遗留 / 下一步：**
- 按 PLAN.md 的 M1 开始：`Vec2/Vec3/Vec4/Mat4`、`tests/unit_tests.cpp`、`showroom_core` 静态库。

---

## 2026-12-20 M1 数学基础完成

**目标：** 建立纯 CPU、可单元测试的向量和矩阵工具，完成平移、缩放、旋转、透视投影与视图变换，为后续光栅化管线提供统一的数学接口。

**改动：**
- `src/core/Vec.h`：`Vec2/Vec3/Vec4`；`Vec3` 的加减、标量乘、点积、叉积、长度、归一化。
- `src/core/Mat4.h`：列主序 `float m[16]`，`m[col * 4 + row]`；`identity/translation/scaling/rotationX/Y/Z/perspective/lookAt`。
- `src/core/Mat4.cpp`：实现上述矩阵；`operator*` 按列主序做 4×4 矩阵乘法；`transform` 做通用齐次变换，`transformPoint` 固定 `w=1`，`transformDirection` 固定 `w=0` 并只取 xyz。
- `tests/unit_tests.cpp`：13 项手算检查，覆盖 `Vec3`、平移、旋转、透视投影、`lookAt` 和乘法顺序。
- `CMakeLists.txt`：新增静态库 `showroom_core` 和可执行目标 `unit_tests`；`showroom` 与 `unit_tests` 都链接 `showroom_core`。

**验证：**
- 命令：`cmake --build D:\PBL\build\debug`，构建 4 个目标成功。
- 命令：`D:\PBL\build\debug\unit_tests.exe`，输出 `ALL PASSED (0 failure(s))`，退出码 0。
- 提交：`54871b7 feat: add Vec2/Vec3/Vec4/Mat4 math core with unit tests`。

**决策：**
- 矩阵按列主序存储，与 OpenGL 的约定一致；以后传给 OpenGL 或对照课程资料不会发生转置错位。
- 不提供 `Mat4 * Vec3` 的 `operator*`：点和方向都是 `Vec3`，编译器无法区分语义，重载只能二选一，必然在某处静默出错。改用 `transformPoint` / `transformDirection` / `transform` 三个显式名字。
- `transformPoint` 返回 `Vec4`：透视投影后 `w = -z_cam`，透视除法需要这个 `w`；仿射变换下 `w` 保持 1，需要三维结果时再取 xyz。
- `lookAt` 采用 `f = normalize(eye - target)`（相机 +Z），`l = normalize(cross(up, f))`，`u = cross(f, l)`，矩阵第三行直接填 `f`。这与“`forward = target - eye` + 第三行填 `-forward`”等价，但少一层负号。
- 透视矩阵用近平面 `top/right` 推导：`t = n * tan(fovY/2)`、`r = t * aspect`，`m[0] = n/r`、`m[5] = n/t`；`m[11] = -1`、`m[15] = 0` 让 `w_clip = -z_cam`。
- 测试期望值全部手算，不为了让代码通过而改测试；测试失败先查实现。

**踩坑：**
- `perspective` 的 `m[14]` 最初漏了系数 2，写成 `-fn/(f-n)`。近平面 `z=-n` 会映射到 NDC `n/(f-n)`，而不是 -1；补成 `-2fn/(f-n)` 后近平面 -1、远平面 +1。
- `operator*` 内层循环最初把乘号写成了加号，`t * s` 实际算成 `t + s`，乘法顺序测试得到 11 而不是 12；改成 `a.m[k*4+row] * b.m[col*4+k]` 后通过。
- `tests/unit_tests.cpp` 里还留着一行无意义的三元表达式（两个分支都返回 `Vec3{}`），不影响测试结果；下次改测试时可以删掉。

**遗留 / 下一步：**
- M2 图像：接入 `stb_image`，实现 `Image`/`Texture` 加载与采样，先用 `assets/textures/floor_marble_tiles.jpg` 验证宽高和像素值。
---

## 2026-12-20 README 补场景俯视规划图

**目标：** 按用户要求，把助手画的场景俯视规划图放进 README 的“场景（历史文物博物馆）”一节，并更新目录说明。

**改动：**
- 新增 docs/images/showroom-topview-plan.png：按定稿场景规格绘制的俯视规划图（主展厅 16×12 m、前厅 4.2×6.5 m、中央椭圆展台、9 件展品 C0/A_*/B_* 编号与位置、起点 S0 相机、坐标轴与尺寸标注）。
- README 场景一节插入该图并配说明；目录树中 docs/images/ 改为该文件。
- 初版误用了用户手绘草图（showroom-topview-sketch.jpg），已按用户澄清删除并换成助手绘制的规划图。

**验证：**
- 图片 1200×1720 PNG，已实际打开检查，文字与图例无遮挡。
- README 中 docs/images/showroom-topview-plan.png 路径存在。

**决策：**
- 规划图是文档示意，不代表渲染程序输出；标注“规划示意，非渲染图，尺寸以 README 为准”。
- 用户手绘草图不属于项目文档，不保留在仓库。

**遗留 / 下一步：**
- 仍按 PLAN.md 的 M2 图像开始下一步开发。