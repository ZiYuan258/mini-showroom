PBL/
├── .vscode/
│   ├── extensions.json      # 推荐扩展
│   └── settings.json        # 团队共享的 VS Code 设置
├── .editorconfig            # 统一缩进、换行、编码
├── .gitattributes           # 换行规则、二进制文件标记
├── .gitignore
├── CMakeLists.txt           # 构建入口
├── CMakePresets.json        # debug / release 配置预设
├── README.md
├── assets/
│   ├── models/              # OBJ 展品、挡光物体等模型
│   ├── textures/            # 纹理图片，至少两张
│   └── scenes/              # 场景配置、实验预设
├── src/
│   ├── main.cpp             # 程序入口
│   ├── app/                 # 窗口、键鼠、帧缓冲显示（唯一依赖 GLFW/OpenGL 的地方）
│   ├── core/                # Vec/Mat、颜色、图像、帧缓冲、日志
│   ├── geometry/            # Mesh、OBJ 读取、Bézier/B 样条、自由曲面采样
│   ├── scene/               # 场景状态：相机、灯光、材质、物体
│   ├── raster/              # 变换、裁剪、背面剔除、光栅化、深度、纹理、着色、阴影
│   ├── raytrace/            # 射线求交、直接光照、一次间接光
│   ├── nav/                 # 漫游控制、参观路线、二维导航图
│   └── experiment/          # 三个对照实验的控制开关和日志钩子
├── experiments/
│   ├── exp1_clip/           # 实验 1 的预测、配置、结果记录
│   ├── exp2_shadow/         # 实验 2
│   └── exp3_indirect/       # 实验 3
├── tests/                   # 单元测试、小模型测试数据
├── docs/                    # 架构说明、按键说明、实验记录
├── tools/                   # 辅助脚本（例如对比图像、统计差异）
└── third_party/             # stb_image.h 等第三方源码
