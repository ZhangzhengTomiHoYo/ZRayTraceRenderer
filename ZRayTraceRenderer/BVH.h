#pragma once
#include <vector>

#include "Scene.h"
#include "SceneObject.h"


class BVH
{
public:
	enum SplitMethod
	{
		SplitMethod_Middle,
		SplitMethod_EqualCount
	};

	struct Node
	{
		AABB aabb;

		int start;
		int count;

		Node* pLeftChild;
		Node* pRightChild;
	};

public:
	BVH(Scene* pScene, SplitMethod splitMethod);
	~BVH();
	Primitive* RayIntersect(Ray ray, Intersection& isect) const;

private:
	Node* BuildNode(int start, int end);
	AABB ComputePrimitivesBounds(int start, int count) const;
	Primitive* RayNodeIntersect(Node* pNode, Ray& ray, Intersection& isect) const;

	static void ReleaseNode(Node* pNode);

private:
	Node* mRootNode = nullptr;
	std::vector<Primitive*> mPrimitives;
	SplitMethod mSplitMethod;
};

