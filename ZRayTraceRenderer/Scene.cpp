#include "Scene.h"

#include "Octree.h"
#include "BVH.h"

Scene::~Scene()
{
    if (mOctree)
    {
        delete mOctree;
    }
    for (auto& obj : mSceneObjects)
    {
        delete obj;
    }
    for (auto& light : mLights)
    {
        delete light;
    }
    for (auto& pair : mMatrials)
    {
        delete pair.second;
    }
	for (auto& pair : mTextures)
	{
		delete pair.second;
	}
}

SceneObject* Scene::CreateSceneObject(const Vector3f& position, const Vector3f& euler, float scale)
{
    SceneObject* pSceneObject = new SceneObject(position, euler, scale);
    mSceneObjects.push_back(pSceneObject);
    return pSceneObject;
}

Texture* Scene::GetOrCreateTexture(const std::string& filePath)
{
	if (mTextures.find(filePath) != mTextures.end())
	{
		return mTextures[filePath];
	}

	Texture* pTexture = Texture::CreateFromFile(filePath);
	if (pTexture == nullptr)
		return nullptr;

	mTextures[filePath] = pTexture;
	return pTexture;
}

AABB Scene::GetBoundingBox() const
{
    AABB aabb;
    for (SceneObject* pSceneObject : mSceneObjects)
    {
        AABB objectBounds = pSceneObject->GetBoundingBox();
        aabb.min = glm::min(aabb.min, objectBounds.min);
        aabb.max = glm::max(aabb.max, objectBounds.max);
    }

    return aabb;
}

void Scene::BuildOctree()
{
    mOctree = new Octree(this);
}

void Scene::BuildBVH()
{
    mBVH = new BVH(this, BVH::SplitMethod::SplitMethod_Middle);
}

SceneObject* Scene::Intersect(Ray& ray, Intersection& isect)
{
    SceneObject* pHitObject = nullptr;
    if (mOctree)
    {
        Primitive* pHitPrimitive = mOctree->RayIntersect(ray, isect);
        if (pHitPrimitive)
        {
            pHitObject = pHitPrimitive->GetSceneObject();
        }
    }
    else if (mBVH)
    {
        Primitive* pHitPrimitive = mBVH->RayIntersect(ray, isect);
        if (pHitPrimitive)
        {
            pHitObject = pHitPrimitive->GetSceneObject();
        }
    }
    else 
    {
        for (const auto& pSceneObject : mSceneObjects)
        {
            if (pSceneObject->Intersect(ray, isect))
            {
                ray.maxt = isect.t;
                pHitObject = pSceneObject;
            }
        }
    }

    return pHitObject;
}

bool Scene::LoadFromXML(const char* filename, int W, int H)
{
    SceneLoader loader;

    if (!loader.LoadFile(filename))
        return false;

    if (!loader.LoadCamera(mCamera, W, H))
        return false;

    if (!loader.LoadMaterials(*this))
        return false;

    if (!loader.LoadSceneObjects(*this))
        return false;

    if (!loader.LoadLights(*this))
        return false;



    return true;
}
