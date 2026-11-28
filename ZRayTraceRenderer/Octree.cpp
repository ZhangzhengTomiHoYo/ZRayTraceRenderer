#include "Octree.h"

static constexpr int MaxOctreeDepth = 15;

Octree::Octree(Scene* pScene)
{
	AABB sceneBoundingBox = pScene->GetBoundingBox();
	mRootNode = new Node(sceneBoundingBox);

	for (SceneObject* pSceneObject : pScene->GetSceneObjects())
	{
		for (Primitive* pPrimitive : pSceneObject->GetPrimitives())
		{
			AddPrimitiveToNode(mRootNode, pPrimitive, 0);
		}
	}
}

Octree::~Octree()
{
	ReleaseNode(mRootNode);
}

Primitive* Octree::RayIntersect(Ray ray, Intersection& isect) const
{
	return RayNodeIntersect(mRootNode, ray, isect);
}

void Octree::AddPrimitiveToNode(Node* pNode, Primitive* pPrimitive, int depth)
{
	if (depth >= MaxOctreeDepth)
	{
		pNode->primitives.push_back(pPrimitive);
		return;
	}
	AABB primitiveAabb = pPrimitive->GetBoundingBox();
	Vector3f nodeSize = pNode->aabb.max - pNode->aabb.min;
	Vector3f nodeCenter = (pNode->aabb.min + pNode->aabb.max) * 0.5f;

	int i = -1; // -1表示压线
	if (primitiveAabb.max.x <= nodeCenter.x)
		i = 0; // x分量上 位于中心的左侧
	else if (primitiveAabb.min.x >= nodeCenter.x)
		i = 1; // x分量上 位于中心右侧

	int j = -1; // -1表示压线
	if (primitiveAabb.max.y <= nodeCenter.y)
		j = 0; // j分量上 位于中心的左侧
	else if (primitiveAabb.min.y >= nodeCenter.y)
		j = 1; // j分量上 位于中心右侧

	int k = -1; // -1表示压线
	if (primitiveAabb.max.z <= nodeCenter.z)
		k = 0; // k分量上 位于中心的左侧
	else if (primitiveAabb.min.z >= nodeCenter.z)
		k = 1; // k分量上 位于中心右侧

	if (i == -1 || j == -1 || k == -1)
	{
		pNode->primitives.push_back(pPrimitive);
		return;
	}

	// k j i
	int childIndex = i | (j << 1) | (k << 2);
	if (pNode->children[childIndex] == nullptr)
	{
		AABB childAABB;
		childAABB.min = pNode->aabb.min + Vector3f(i, j, k) * nodeSize * 0.5f;
		childAABB.max = childAABB.min + nodeSize * 0.5f;
		pNode->children[childIndex] = new Node(childAABB);
	}

	AddPrimitiveToNode(pNode->children[childIndex], pPrimitive, depth+1);
}

void Octree::ReleaseNode(Node* pNode)
{
	for (int i = 0; i < 8; i++)
	{
		if (pNode->children[i] != nullptr)
		{
			ReleaseNode(pNode->children[i]);
		}
	}

	delete pNode;
}

Primitive* Octree::RayNodeIntersect(Node* pNode, Ray ray, Intersection& isect)
{
	if (!RayAabbIntersect(ray, pNode->aabb))
	{
		return nullptr;
	}

	Primitive* pResultPrimitive = nullptr;
	for (Primitive* pPrimitive : pNode->primitives)
	{
		Ray r = ray;
		if (pPrimitive->Intersect(r, isect))
		{
			pResultPrimitive = pPrimitive;
			ray.maxt = isect.t;
		}
	}

	for (int i = 0; i < 8; i++)
	{
		Node* pChildNode = pNode->children[i];
		if (pChildNode)
		{
			Primitive* pPrimitive = RayNodeIntersect(pChildNode, ray, isect);
			if (pPrimitive)
			{
				pResultPrimitive = pPrimitive;
				ray.maxt = isect.t;
			}
		}
	}

	return pResultPrimitive;
}
