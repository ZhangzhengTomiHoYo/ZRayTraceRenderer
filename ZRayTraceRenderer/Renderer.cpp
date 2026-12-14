#include <thread>
#include <chrono>
#include <iostream>
#include <vector>
#include <MiniFB.h>

#include "Renderer.h"
#include "Common.h"
#include "Material.h"

Renderer::Renderer() {} ;

Renderer::Renderer(const char* filename, int minDepth, int maxDepth, int width, int height) : mMinDepth(minDepth), mMaxDepth(maxDepth), mViewportWidth(width), mViewportHeight(height)
{
    mScene = new Scene();
    bool result = mScene->LoadFromXML(filename, width, height);
    if (!result)
    {
        throw std::runtime_error("Failed to load scene data!");
    }
    //mScene->BuildOctree();
    mScene->BuildBVH();
};

Renderer::~Renderer() 
{
    if (mScene)
    {
        delete mScene;
    }
};

void Renderer::Run()
{
    struct mfb_window* window = mfb_open_ex("ZRayTraceRenderer", mViewportWidth, mViewportHeight, MFB_WF_RESIZABLE);
    if (window == NULL)
        return;

    // 窗口/视口 上每个像素点的颜色，以32位整数表示，格式为0xAARRGGBB
    mBuffer = static_cast<uint32_t*>(malloc(mViewportWidth * mViewportHeight * 4));

    int numThreads = std::thread::hardware_concurrency();
    std::vector<std::thread> renderThreads(numThreads);
    for (int i = 0; i < numThreads; i++)
    {
        renderThreads[i] = std::thread(&Renderer::RunRenderThread, this);
        renderThreads[i].detach();
    }

    mfb_update_state state;
    do {
        state = mfb_update_ex(window, mBuffer, mViewportWidth, mViewportHeight);

        if (state != MFB_STATE_OK)
            break;

    } while (mfb_wait_sync(window));

    free(mBuffer);
    mBuffer = NULL;
    window = NULL;

}

//Color Renderer::GetIrridance(Ray& ray)
//{
//    Intersection isect;
//    if (!mScene->Intersect(ray, isect))
//    {
//        return Color(0, 0, 0);
//    }
//
//    Color E(0, 0, 0);
//
//    // E(p)
//    for (Light* pLight : mScene->GetLights())
//    {
//        float pdf;
//        Vector3f sourcePos;
//        Color L = pLight->GetRadiance(isect.position, sourcePos, pdf);
//
//        // 检测交点到光源有没有遮挡
//        // 求 ShadowRay
//        Ray shadowRay;
//        shadowRay.o = isect.position;
//        shadowRay.d = glm::normalize(sourcePos - isect.position);
//        shadowRay.mint = 1e-4f;
//        shadowRay.maxt = glm::length(sourcePos - isect.position);
//
//        Intersection shadowIsect;
//        if (mScene->Intersect(shadowRay, shadowIsect))
//        {
//            continue;
//        }
//
//        float cosTheta = glm::dot(isect.normal, shadowRay.d);
//
//        E += L * glm::max(cosTheta, 0.0f);
//    }
//
//    return E;
//}

Color Renderer::GetRadiance(Ray& ray, int depth, bool bPrevIsSpecular)
{
    if (depth > mMaxDepth)
    {
        return Color(0, 0, 0);
    }

    // 俄罗斯轮盘
    static const float SurvivalProbability = 0.8f;
    float RewardFactor = 1.0f;
    if (depth >= mMinDepth)
    {
        float K = Random01();
        if (K > SurvivalProbability)
        {
            return Color(0, 0, 0);
        }
        RewardFactor = 1.0f / SurvivalProbability;
    }

    Intersection isect;
    SceneObject* pSceneObject = mScene->Intersect(ray, isect);
    if (pSceneObject == nullptr)
    {
        return Color(0, 0, 0);
    }
    Material* pMaterial = pSceneObject->GetMaterial();
    Matrix3x3 localToWorld = makeCoordinateSystem(isect.normal);
    Matrix3x3 worldToLocal = glm::inverse(localToWorld);
    Vector3f wo = worldToLocal * (-ray.d);

    Color Lo(0, 0, 0);

    Matrix3x3 TBN = makeCoordinateSystem(isect.shadingNormal, isect.tangent);

    Vector3f shadingNormal = isect.shadingNormal;
    if (pMaterial->GetNormalMap())
    {
        float bumpScale = pMaterial->GetBumpScale();
        Vector3f n = pMaterial->GetNormalMap()->Sample<Color>(isect.uv) * 2.0f - 1.0f;
        n = glm::mix(Vector3f(0, 0, 1), n, bumpScale);
        n = glm::normalize(n);

        // 从TBN空间转到世界空间
        shadingNormal = TBN * n;
    }

    // 自发光
    // 多数游戏引擎放在material上 但本项目放在sceneobject上
    // 因为一个物体有很多primitive 有很多子material 有很多自发光
    Color Le = pSceneObject->GetEmissive();
    if (bPrevIsSpecular || depth == 0)
    {
        Lo += Le;
    }

    // 直接光照：
    if (!pMaterial->IsSpecular())
    {
        // E(p)
        for (Light* pLight : mScene->GetLights())
        {
            float pdf;
            Vector3f sourcePos;
            Color Li = pLight->GetRadiance(isect.position, sourcePos, pdf);

            // 检测交点到光源有没有遮挡
            // 求 ShadowRay
            Ray shadowRay;
            shadowRay.o = isect.position;
            shadowRay.d = glm::normalize(sourcePos - isect.position);
            shadowRay.mint = 1e-4f;
            shadowRay.maxt = glm::length(sourcePos - isect.position) - 1e-3f;

            Intersection shadowIsect;
            if (mScene->Intersect(shadowRay, shadowIsect))
            {
                continue;
            }

            //float cosTheta = glm::dot(isect.normal, shadowRay.d);
            // 变成着色法线和 的数量积
            float cosTheta = glm::dot(shadingNormal, shadowRay.d);
            Vector3f wi = worldToLocal * shadowRay.d;
            Color brdf = pMaterial->BRDF(isect.uv, wo, wi);
            Lo += brdf * Li * glm::max(cosTheta, 0.0f) / glm::max(1e-5f, pdf);
        }
    }

    // 间接光照：

    // 反射：
    {
        float pdf;
        Vector3f wi = pMaterial->SampleWi(isect.uv, wo, pdf);
        // 学习 Cook-Torrance材质 时 对GGX材质进行重要性采样 
        // 有可能造成pdf小于等于0
        if (pdf > 0)
        {
            Color brdf = pMaterial->BRDF(isect.uv, wo, wi);
            Ray r;
            r.d = localToWorld * wi;
            r.o = isect.position;
            r.mint = 1e-3f;

            // 使用着色法线
            float cosTheta = glm::dot(shadingNormal, r.d);
            // 同号 也就是说 着色法线 和 wi与几何法线 在同一个方向的表面
            if (wi.z * cosTheta > 0)
            {
                Color Li = GetRadiance(r, depth + 1, pMaterial->IsSpecular());
                Lo += brdf * Li * std::fabs(cosTheta) / glm::max(1e-5f, pdf);
            }
        }
    }
    // 折射
    Vector3f wt;
    if (pMaterial->SampleWt(wo, wt))             // 材质没有折射 或 能折射但全反射; 形参 wi wt 但传参 wo wt
    {
        Color btdf = pMaterial->BTDF(wo, wt);    // 注意这里 形参是 wt wi 但是传参要反过来
        Ray refractRay;
        refractRay.d = localToWorld * wt;
        refractRay.o = isect.position;
        refractRay.mint = 1e-3f;
        Color Li = GetRadiance(refractRay, depth + 1, pMaterial->IsSpecular());
        Lo += btdf * Li * fabs(wt.z);            // 注意使用的是绝对值 因为材质可以考虑背面了
    }
    
    //// 间接光照：
    //if (pMaterial->IsSpecular())
    //{
    //    // 反射：
    //    // wo是局部坐标系
    //    Vector3f wi(-wo.x, -wo.y, wo.z);
    //    Color brdf = pMaterial->BRDF(wo, wi);
    //    Ray indirectRay;
    //    indirectRay.o = isect.position;
    //    indirectRay.d = localToWorld * wi;
    //    indirectRay.mint = 1e-3f;
    //    indirectRay.maxt = 1000.0f;
    //    Color Li = GetRadiance(indirectRay, depth+1);
    //    // Lo += brdf * Li * glm::dot(wi, isect.normal);
    //    // 因为 isect.normal 是 0,0,1
    //    Lo += brdf * Li * fabs(wi.z);                // 注意使用的是绝对值 因为材质可以考虑背面了

    //    // 折射：
    //    {
    //        Vector3f wi;
    //        if (pMaterial->SampleWt(wo, wi))             // 材质没有折射 或 能折射但全反射; 形参 wi wt 但传参 wo wt
    //        {
    //            Color btdf = pMaterial->BTDF(wo, wi);    // 注意这里 形参是 wt wi 但是传参要反过来
    //            Ray refractRay;
    //            refractRay.d = localToWorld * wi;
    //            refractRay.o = isect.position;
    //            refractRay.mint = 1e-3f;
    //            Color Li = GetRadiance(refractRay, depth + 1);
    //            Lo += btdf * Li * fabs(wi.z);            // 注意使用的是绝对值 因为材质可以考虑背面了
    //        }
    //    }
    //}
    //else
    //{
    //    /*
    //    // 间接光照
    //    const int N = 1;

    //    // 蒙特卡洛 随机球坐标
    //    float theta = Random(0.0f, 0.5f * PI);
    //    float phi = Random(0.0f, 2.0f * PI);

    //    // 球坐标系 转 笛卡尔坐标系
    //    Vector3f wi = getSphericalCoordinate(theta, phi);
    //    */

    //    //Vector3f wi = UniformSampleHemisphere();
    //    float pdf;
    //    Vector3f wi = pMaterial->SampleWi(wo, pdf);


    //    // 入射光线改变 brdf重新求
    //    Color brdf = pMaterial->BRDF(wo, wi);

    //    // 局部转世界
    //    Ray indirectRay;
    //    indirectRay.d = localToWorld * wi;
    //    indirectRay.o = isect.position;
    //    indirectRay.mint = 1e-3f;
    //    indirectRay.maxt = 1000.0f;
    //    // 求这条间接光的radiance 递归
    //    Color Li = GetRadiance(indirectRay, depth + 1);
    //    // 将复杂积分 变成 蒙特卡洛积分
    //    //Lo += brdf * Li * cos(theta) * sin(theta) * PI * PI;
    //    //Lo += brdf * Li * wi.z * 2.0f * PI;
    //    Lo += brdf * Li * wi.z / glm::max(1e-5f, pdf);
    //}



    return Lo * RewardFactor;
}

// NOTE: 渲染代码阅读入口
Color Renderer::RenderPixel(int x, int y)
{
    // SSAA
    static const int N = 1000;
    Color resultColor{ 0,0,0 };
    for (size_t i = 0; i < N; i++)
    {
        float px = x + glm::linearRand(0.0f, 1.0f);
        float py = y + glm::linearRand(0.0f, 1.0f);

        Color color = RenderSubPixel(px, py);
        resultColor += (color / static_cast<float>(N));
    }

    return resultColor;
}

Color Renderer::RenderSubPixel(float x, float y)
{
    Ray ray = mScene->GetCamera().GetRay(x, y);
    return GetRadiance(ray, 0, false);
}

// 渲染线程的入口函数
void Renderer::RunRenderThread()
{
    // 读取当前屏幕的下一个像素
    while (true)
    {
        int pixelIndex = mCurrentPixelIndex.fetch_add(1);

        if (pixelIndex >= mViewportHeight * mViewportWidth)
            break;

        int x = pixelIndex % mViewportWidth;
        int y = pixelIndex / mViewportWidth;

        // buffer 32位 为 一个元素
        // MiniFB窗口库 布局为 ARGB
        // r 最大为 255 从低位往高位占8位 从低往高第8位 现在要变成 从低往高第24位 所以左移16位 
        // 使用或运算 只要有一个为1就为1
        Color color = RenderPixel(x, y);
        uint32_t r = glm::clamp(static_cast<uint32_t>(std::round(color.r * 255.0f)), 0u, 255u);
        uint32_t g = glm::clamp(static_cast<uint32_t>(std::round(color.g * 255.0f)), 0u, 255u);
        uint32_t b = glm::clamp(static_cast<uint32_t>(std::round(color.b * 255.0f)), 0u, 255u);
        mBuffer[y * mViewportWidth + x] = (r << 16) | (g << 8) | (b);
    }
}
