# 素材说明（Assets）

本目录存放展厅使用的外部模型和纹理。所有素材均为 **CC0（公有领域贡献）**，可自由使用、修改和分发，无需署名。为学术规范，这里逐件记录来源。

## 授权总说明

- 全部素材来自 [Poly Haven](https://polyhaven.com/)，其[素材许可页](https://polyhaven.com/license)声明站内所有 HDRI、纹理与 3D 模型均为 **CC0**（"no rights reserved"，等同于公有领域）。
- CC0 不要求署名，但本文件仍记录原始作者，便于追溯。
- 原始下载格式为 glTF 2.0（含几何 `.bin`、材质引用的 baseColor 贴图）。项目保留转换后的 Wavefront OBJ + MTL + **每件模型自带基色贴图**，因为这样 9 件展品能凭贴图一眼区分（青花、木纹、黄铜、铜绿……），而不是共用同一套材质参数。

## 模型清单（9 件，均带自带贴图）

9 件均为外部 OBJ，对应展厅中的 9 个展位。椭圆展台、角座、墙体、挡光板属于程序生成几何，不在本清单内。

| 用途编号 | 项目文件名 | 原始素材 | 作者 | 三角面 | 材质分组数 | 自带贴图（去重后） |
|---|---|---|---:|---:|---|---|
| C0 中央大件 | `central_marble_bust.obj` | [Marble Bust 01](https://polyhaven.com/a/marble_bust_01) | Rico Cilliers | 17,456 | 1 | `marble_bust_01_diff_2k.jpg`（大理石胸像） |
| A_E 展台东 | `vase_brass.obj` | [Brass Vase 02](https://polyhaven.com/a/brass_vase_02) | Rico Cilliers | 6,890 | 1 | `brass_vase_02_diff_2k.jpg`（黄铜长颈瓶） |
| A_W 展台西 | `vase_ceramic_antique.obj` | [Antique Ceramic Vase 01](https://polyhaven.com/a/antique_ceramic_vase_01) | James Ray Cock | 9,408 | 1 | `antique_ceramic_vase_01_diff_2k.jpg`（青花瓷瓶） |
| A_N 展台北 | `lamp_oil.obj` | [Vintage Oil Lamp](https://polyhaven.com/a/vintage_oil_lamp) | Monsta3D | 7,208 | **3** | 灯身 `vintage_oil_lamp_diff_2k.jpg`、玻璃 `vintage_oil_lamp_glass_diff_2k_rgba.png`、火焰 `vintage_oil_lamp_flame_diff_2k_rgba.png` |
| A_S 展台南 | `pot_terracotta.obj` | [Planter Pot Clay](https://polyhaven.com/a/planter_pot_clay) | Amal Kumar | 3,080 | 1 | `planter_pot_clay_diff_2k.jpg`（古旧陶盆） |
| B_NE 东北角 | `katana.obj` | [Antique Katana 01](https://polyhaven.com/a/antique_katana_01) | Tal Swicegood | 6,670 | 1 | `antique_katana_01_diff_2k.jpg`（日本古刀） |
| B_NW 西北角 | `dagger.obj` | [Ornate Medieval Dagger](https://polyhaven.com/a/ornate_medieval_dagger) | Sofia Pahaoja | 6,290 | 1 | `ornate_medieval_dagger_diff_2k.jpg`（中世纪短剑+剑鞘） |
| B_SE 东南角 | `statue_bronze_whale.obj` | [Bronze Whale Statue](https://polyhaven.com/a/bronze_whale_statue) | Tina | 3,816 | 1 | `bronze_whale_statue_diff_2k.jpg`（铜绿鲸鱼雕塑） |
| B_SW 西南角 | `carving_elephant.obj` | [Carved Wooden Elephant](https://polyhaven.com/a/carved_wooden_elephant) | Greg Zaal | 2,752 | 1 | `carved_wooden_elephant_diff_2k.jpg`（木雕小象） |

**合计 63,570 个三角面、9 个 OBJ、9 个 MTL、11 张模型基色贴图、2 张场景纹理，共 19.9 MB。**

### 每件模型的目录结构

```text
assets/models/
├── central_marble_bust.obj / .mtl
├── central_marble_bust_textures/
│   └── marble_bust_01_diff_2k.jpg
├── lamp_oil.obj / .mtl              ← 3 个材质分组
├── lamp_oil_textures/
│   ├── vintage_oil_lamp_diff_2k.jpg            灯身（OPAQUE）
│   ├── vintage_oil_lamp_glass_diff_2k_rgba.png 玻璃（BLEND，带透明通道）
│   └── vintage_oil_lamp_flame_diff_2k_rgba.png 火焰（BLEND，带透明通道）
├── ... 其余 7 件类似
```

- 每个 MTL 里用 `newmtl <名称>`、`map_Kd <相对路径>` 指向对应贴图；OBJ 里用 `usemtl <名称>` 把面分到各材质组。
- 渲染器**必须按材质组分别采样**（`lamp_oil` 3 组，其余各 1 组）；不能整模型套同一张贴图或同一个高光/粗糙参数。
- 这些是 **基色/漫反射贴图（baseColor / albedo）**，本身不含光照。高光、环境光、漫反射仍由自写光照程序计算；金属/大理石/陶土的不同“光泽感”可在板载基色贴图的基础上结合材质参数（高光强度、光泽度）或项目自定的简化方案。若后续想更接近 PBR，可再补 Roughness / Metalness（AR M）贴图；目前先以基色贴图为准。

### 透明材质的特别说明（重要）

`lamp_oil` 的**玻璃灯罩**和**火焰**在原 glTF 中是 `alphaMode: BLEND`。Poly Haven 把透明图作为独立的 `*_alpha_2k.png` 灰度图提供。转换脚本自动把它们与基色图合成为 RGBA PNG：

- `vintage_oil_lamp_glass_diff_2k_rgba.png`：alpha 平均仅约 36/255，表示玻璃近乎透明，从 RGB 平均约 0.02、亮度较低看，玻璃主要靠半透明暗色边缘表现反光；渲染时请按**半透明混合**（或 alpha 测试/混合）处理，不能当不透明纯色画。
- `vintage_oil_lamp_flame_diff_2k_rgba.png`：火焰外缘 alpha 渐变到 0，平均约 41/255，仅 8 个三角面；建议用**加色混合**或带透明度的混合绘制。

如果早期渲染器暂不支持透明混合，可先跳过玻璃/火焰两个材质组并在课程报告里说明；但最终建议支持。

### 朝向、原点与基准高度

- 所有 OBJ 均为 **Y 轴向上**，与原 glTF 一致，没有额外旋转；三角面绕序与原模型一致。
- 原点不完全在模型底面：`katana` 最低 y ≈ −0.307，`dagger` 最低 y ≈ −0.079，其余基本在 y ≈ 0。加载时**必须按包围盒最低点把底面对齐到摆放高度**，不能假设原点就是落地点。
- 尺寸单位是米，但和真实文物不必一致，摆放时按场景视觉比例统一缩放。

### 纹理坐标约定

- 转换时已把 glTF 的 UV（原点左上）转换为 **OBJ/OpenGL 约定（原点左下）**，所以 OBJ 里的 `vt` 已经是 `(u, 1 - v_gltf)`。
- 采样时：`u = vt.u`，图像行 `row = (1 - vt.v) * (texHeight - 1)`（或使用 OpenGL 纹理坐标系，把图像底行作为 v=0）。**不要再对 OBJ 的 `vt` 做额外翻转。**
- 模型贴图均是可平铺或独立 UV 展开的 2K JPG/PNG；`vase_ceramic_antique` 等 UV 展开图里有大片留白，按实际 `vt` 采样即可，不要用自动“整图贴满”的方式。

## 场景纹理清单（2 张必需纹理）

| 编号 | 项目文件名 | 原始素材 | 作者 | 分辨率 | 平铺尺度 | 用途 |
|---|---|---|---|---|---|---|
| T1 | `floor_marble_tiles.jpg` | [Floor Tiles 02](https://polyhaven.com/a/floor_tiles_02) | Rob Tuytel | 2048 × 2048 | 2 m × 2 m | 大厅与前厅地板，接影面 |
| T2 | `wall_stone_slates.jpg` | [Castle Wall Slates](https://polyhaven.com/a/castle_wall_slates) | Rob Tuytel | 2048 × 2048 | 2.5 m × 2.5 m | 大厅与**前厅两侧墙**（展厅墙面） |

- T1 是暖米色大理石方砖，砖缝清晰；T2 是灰褐色板岩砌块，石块轮廓明显。两者都有明确方向性，便于观察墙壁与地面的纹理连续性；M25 实验 1 使用 T1 地砖作为裁剪观测面。
- 两张都是 **漫反射贴图**。法线、粗糙度、AO 等 PBR 贴图本项目暂时不需要。
- 平铺尺度用于把纹理坐标换算成世界尺度：地板面 16 m × 12 m 约重复 8 × 6 次，墙面按高度重复。

## 转换流程与工具

原始 glTF 由 [tools/gltf_to_obj.py](../tools/gltf_to_obj.py) 转换成 OBJ/MTL/贴图：

```powershell
python tools/gltf_to_obj.py <模型目录> <输出目录> --name <项目文件名>
```

产物：`<模型文件名>.obj`、`.mtl`、`<模型文件名>_textures/` 目录（内含按模型引用的基色贴图；带 `*_alpha_*` 同名灰度图时自动合成 RGBA PNG）。

转换脚本只处理 Poly Haven 这类结构：单一场景、非交错访问器、`POSITION`/`NORMAL`/`TEXCOORD_0`、三角形索引、多个材质分组。遇到稀疏访问器、交错缓冲区、非三角图元或形态目标会直接报错，不会静默产出错误网格。本批模型共 9 个、全部通过转换；`horse_statue_01` 因带形态目标（morph target）未被采用。

### 关于原始 glTF 的贴图细节保留

原 glTF 的 PBR 元数据（roughnessFactor、metallicFactor、KHR_materials_specular 等）没有被写进 MTL；本项目的材质系统自行决定高光/粗糙参数，转换只负责保证 **基色贴图与 UV 对应正确**。如果后续想按模型自动继承金属/粗糙度，可再扩展脚本读取 ARM 贴图。

## 已知限制

- `lamp_oil` 的透明通过合并 `*_alpha_2k.png` 的 **L 通道**得到（该 PNG 是 LA 模式，L 才是实际透明度，A 全为 255）；请勿误用 A 通道。
- 转换脚本 `--no-flip-v` 可输出 glTF 原始 UV 方向，但本项目已统一用默认的翻转后 OBJ 约定；如果重转后改了参数，必须同步渲染器的采样公式。

## 后续可选素材

- 椭圆展台、角座、挡光板：程序生成，不需要外部素材。
- 若后续需要额外纹理贴展台：可从 Poly Haven 取 `marble_01` 或 `marble_tiles`（同为 CC0）。
- 若需要更多文物：同站 `antique_estoc`、`ornate_medieval_mace`、`kite_shield`、`ornate_mirror_01` 等均可用同一流程转换。
