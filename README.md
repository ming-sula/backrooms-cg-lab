# 低恐后室：第一人称程序化漫游场景（计算机图形图像处理上机）

计科12404 易鸿轩

## 技术栈
C++17 + OpenGL 3.3 Core（GLFW 3.4 源码编译 / GLAD gl=3.3 core+loader / GLM 0.9.8.5），MSVC(VS2022) + CMake。
无游戏引擎、无渲染框架、无模型/场景加载库；无任何外部图片、模型、贴图、音频。

## 目录
- `src/main.cpp`：主程序（几何构建、光照、雾、碰撞、小地图、FPS 标题、巡场截图）
- `src/Shader.h`：运行时读取独立 `.vert/.frag` 并编译链接
- `src/Camera.h`：第一人称相机（WASD + 鼠标）
- `src/MazeGen.h`：随机迷宫 + 高度场（坡道/平地）+ 连通性/走廊/转角/分支校验 + 碰撞查询
- `src/TextureGen.h`：运行时 fBm/值噪声/哈希合成 4 张程序化贴面（墙纸/地毯/天花板/灯板）
- `src/glad.c`、`opengl_env/include/{GLFW,glad,KHR}`、`opengl_env/libs/glfw3.lib`、`opengl_env/glm_root`
- `shaders/scene.vert|frag`、`shaders/map.vert|frag`
- `screenshots/`：巡场截图（PNG）
- `项目说明文档.docx`：设计意图、要求对照、截图

## 编译运行
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
build\Debug\backrooms_app.exe                 # 交互漫游：WASD 移动 / 鼠标视角 / Shift 加速 / F1 截图 / Esc 退出
build\Debug\backrooms_app.exe --tour --seed 20261128   # 自动巡场并输出 screenshots/shot_XX.bmp
```

## 上机约束落实
- 随机布局：递归回溯迷宫（连通）+ 指标校验（直走廊≥6、转角≥4、分支≥1），高度场含上坡/下坡/平地；
- 第一人称 WASD + 圆形碰撞（分轴尝试），贴合地面插值高度，不穿墙/不掉出/不穿模；
- 雾：线性雾（fogFar 缓慢“呼吸”）；光照：5 盏荧光灯=5 个点光源，1/(1+0.22d+0.10d²) 衰减，1 盏闪烁、1 盏常灭；
- 标题栏 0.5s 刷新 FPS 与相机坐标；右上角俯视小地图（墙/灯/玩家箭头）；
- 着色器为独立 .vert/.frag 运行时加载；几何与纹理全部代码生成；
- 低恐元素（均为渐变式，无突然全屏强闪/血腥/肢体）：墙纸水渍、灯管平滑闪烁、坏灯黑暗区、雾呼吸、相机微浮、地毯潮斑。
