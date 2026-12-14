# ZRayTraceRenderer

学习光线追踪时，用 C++ 写的一个多线程 CPU 路径追踪器。

![Cornell Box 渲染效果：红蓝墙面、金属球与木纹小牛](assets/render.png)

## 一、已实现功能

### 1. 渲染框架与几何求交

- [x] 多线程渲染，按像素动态分配任务
- [x] 相机射线生成、观察矩阵、投影矩阵与视口变换
- [x] 球体、圆盘、三角形的射线求交
- [x] 模型变换（TRS）与世界空间到模型空间的转换
- [x] 超级采样抗锯齿（SSAA）

### 2. 场景与直接光照

- [x] 场景、物体与图元分层管理（Scene / SceneObject / Primitive）
- [x] 从 XML 加载相机、物体、材质与光源
- [x] 平行光、点光源、聚光灯与阴影射线
- [x] 局部坐标系构建与世界空间变换

### 3. 路径追踪与重要性采样

- [x] 蒙特卡洛积分估计间接光照
- [x] 俄罗斯轮盘（Russian Roulette）控制路径长度
- [x] 圆盘、半球、三角形与球面的均匀采样
- [x] Lambert 余弦加权半球采样
- [x] 自发光物体与面光源显式采样（NEE），避免重复计入自发光

### 4. 材质模型

#### 4.1 理想表面

- [x] **Lambert** 理想漫反射。同一处表面在固定光照下，从各个方向看亮度相同。
- [x] **理想镜面反射与折射**。导体只追踪镜面反射，绝缘体还考虑折射和全反射。

#### 4.2 引入表面粗糙度

- [x] **Oren–Nayar（ON）** 粗糙漫反射。在 Lambert 的基础上考虑微表面的倾斜，粗糙度为零时退化为 Lambert。
- [x] **Torrance–Sparrow（TS）** 粗糙镜面反射。微表面的法线方向各不相同，反射光分布在理想镜面方向周围。用分布指数控制高光宽度。

#### 4.3 组合漫反射与镜面反射

- [x] **Cook–Torrance**。用金属度调节漫反射和镜面反射的占比，用粗糙度控制高光宽度，并对 GGX 分布进行重要性采样。

### 5. 纹理与模型

- [x] 纹理寻址（钳位、重复）与过滤（最近邻、双线性插值）
- [x] 切线空间（TBN）、法线贴图与凹凸强度调节
- [x] OBJ 模型加载与顶点法线插值

### 6. 空间加速与内存管理

- [x] 轴对齐包围盒（AABB）与 Slab 射线求交
- [x] 八叉树（Octree）空间划分与递归求交
- [x] 层次包围盒（BVH）构建与最近交点查询
- [x] BVH 等数量划分与空间中点划分
- [x] 使用内存池分配八叉树与 BVH 节点

## 二、代码架构

```text
main
 └── Renderer
      ├── Scene
      │    ├── SceneLoader
      │    ├── Camera
      │    ├── SceneObject
      │    │    ├── Primitive
      │    │    │    ├── Sphere
      │    │    │    ├── Disk
      │    │    │    └── Triangle
      │    │    └── Material
      │    ├── Light
      │    ├── Texture
      │    ├── Octree
      │    └── BVH
      ├── 工作线程：像素采样与光照计算
      └── 主线程：MiniFB 窗口显示
```

| 文件 | 职责 |
| --- | --- |
| [Renderer.cpp](ZRayTraceRenderer/Renderer.cpp) | 渲染主循环、像素采样、光照积分 |
| [Common.h](ZRayTraceRenderer/Common.h) | 数学工具、坐标系变换与采样算法 |
| [Scene.cpp](ZRayTraceRenderer/Scene.cpp) | 场景资源管理与射线求交 |
| [SceneLoader.cpp](ZRayTraceRenderer/SceneLoader.cpp) | 解析 XML 场景文件，加载 OBJ 模型 |
| [Material.cpp](ZRayTraceRenderer/Material.cpp) | 材质模型、BRDF、BTDF 与重要性采样 |
| [Light.cpp](ZRayTraceRenderer/Light.cpp) | 光源采样与入射辐亮度计算 |
| [BVH.cpp](ZRayTraceRenderer/BVH.cpp) | BVH 构建与遍历 |
| [Octree.cpp](ZRayTraceRenderer/Octree.cpp) | 八叉树构建与遍历 |
| [MemoryPool.h](ZRayTraceRenderer/MemoryPool.h) | 为 BVH 和八叉树节点分配内存 |

## 三、核心渲染流程

每个工作线程取出一个像素，在像素内随机采样。每个采样点生成一条相机射线，由 `Renderer::GetRadiance()` 递归计算辐亮度，最后对所有样本取平均得到像素颜色。

```text
RunRenderThread             领取下一个像素
    ↓
RenderPixel                 像素内随机采样
    ↓
RenderSubPixel              生成相机射线
    ↓
GetRadiance
    ├── 检查最大递归深度
    ├── 俄罗斯轮盘
    ├── Scene::Intersect    查找最近交点
    ├── 构建局部坐标系与 TBN
    ├── 采样法线贴图，更新着色法线
    ├── 累加自发光 Le（相机直视或上一次为镜面事件）
    ├── 直接光照（非镜面材质）
    │    ├── 采样光源
    │    ├── 发射阴影射线，判断遮挡
    │    └── 计算 BRDF，累加直接光照
    ├── 间接光照（反射）
    │    ├── SampleWi       采样反射方向
    │    ├── BRDF           计算反射分布
    │    └── GetRadiance    递归追踪反射射线
    └── 折射
         ├── SampleWt       求折射方向
         ├── BTDF           计算透射分布
         └── GetRadiance    递归追踪折射射线
```
