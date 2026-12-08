#include "BVH.h"
#include "MemoryPool.h"

static const int MaxPrimitivePerNode = 3;

BVH::BVH(Scene* pScene)
{
	for (SceneObject* pSceneObject : pScene->GetSceneObjects())
	{
		const std::vector<Primitive*>& primitives = pSceneObject->GetPrimitives();
		mPrimitives.insert(mPrimitives.end(), primitives.begin(), primitives.end());
	}

	mRootNode = BuildNode(0, mPrimitives.size());
}

BVH::~BVH()
{
	ReleaseNode(mRootNode);
}

Primitive* BVH::RayIntersect(Ray ray, Intersection& isect) const
{
	return RayNodeIntersect(mRootNode, ray, isect);
}

BVH::Node* BVH::BuildNode(int start, int count)
{
	void* mem = MemoryPool::GetInstance().Allocate(sizeof(Node));
	Node* pNode = new (mem) Node();
	pNode->start = start;
	pNode->count = count;
	pNode->aabb = ComputePrimitivesBounds(start, count);

	// 当节点数较少时 停止递归
	if (count <= MaxPrimitivePerNode)
	{
		return pNode;
	}

	// 创建子节点
	int axis = 0;
	Vector3f aabbSize = pNode->aabb.max - pNode->aabb.min;
	if (aabbSize.y > aabbSize.x)
		axis = 1;
	if (aabbSize.z > aabbSize.y)
		axis = 2;

	// Partition/分区算法 快排思想
	int leftCount = count / 2;
	std::nth_element(mPrimitives.begin() + start, mPrimitives.begin() + start + leftCount, mPrimitives.begin() + start + count,
		[axis](const Primitive* p1, const Primitive* p2) {
			Vector3f c1 = p1->GetCenter();
			Vector3f c2 = p2->GetCenter();
			return c1[axis] < c2[axis];
		});
	pNode->pLeftChild = BuildNode(start, leftCount);
	pNode->pRightChild = BuildNode(start + leftCount, count - leftCount);

	return pNode;
}

AABB BVH::ComputePrimitivesBounds(int start, int count) const
{
	AABB aabb;
	for (int i = start; i < start + count; i++)
	{
		const Primitive* pPrimitive = mPrimitives[i];
		AABB primitiveAabb = pPrimitive->GetBoundingBox();
		aabb.max = glm::max(aabb.max, primitiveAabb.max);
		aabb.min = glm::min(aabb.min, primitiveAabb.min);
	}

	return aabb;
}

Primitive* BVH::RayNodeIntersect(Node* pNode, Ray& ray, Intersection& isect) const
{
	// 与当前节点的AABB没有相交
	if (!RayAabbIntersect(ray, pNode->aabb))
	{
		return nullptr;
	}

	// 当节点是叶子节点
	if (pNode->pLeftChild == nullptr && pNode->pRightChild == nullptr)
	{
		Primitive* pHitPrimitive = nullptr;
		// 遍历所有图元
		for (int i = pNode->start; i < pNode->start + pNode->count; i++)
		{
			Primitive* pPrimitive = mPrimitives[i];
			if (pPrimitive->Intersect(ray, isect))
			{
				ray.maxt = isect.t;  // 不断更新，找到最先相交的 min的逻辑已经在Intersect函数内完成
				pHitPrimitive = pPrimitive;
			}
		}

		return pHitPrimitive;
	}

	// 非叶子节点
	Primitive* pLeftHit = RayNodeIntersect(pNode->pLeftChild, ray, isect);
	Primitive* pRightHit = RayNodeIntersect(pNode->pRightChild, ray, isect);

	if (pRightHit)
		return pRightHit;  // 同上 若代码写在后面的相交了 那一定是更近的

	return pLeftHit;
}

void BVH::ReleaseNode(Node* pNode)
{
	if (pNode->pLeftChild)
		ReleaseNode(pNode->pLeftChild);

	if (pNode->pRightChild)
		ReleaseNode(pNode->pRightChild);

	//delete pNode;
	pNode->~Node();  // 从内存池分配的内存 所以使用析构 虽然Node也没什么好析构 但保持好的编码习惯
}


