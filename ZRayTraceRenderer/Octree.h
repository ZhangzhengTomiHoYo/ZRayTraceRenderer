#pragma once
#include "Ray.h"
#include "Primitive.h"
#include "Scene.h"

class Octree
{
	struct Node
	{
		AABB aabb;

		//std::vector<Primitive*> primitives;
		Primitive* head = nullptr;

		Node* children[8] = { nullptr };

		Node(const AABB& aabb) : aabb(aabb) {}
	};

public:
	Octree(Scene* pScene);
	~Octree();

	Primitive* RayIntersect(Ray ray, Intersection& isect) const;

private:
	static void AddPrimitiveToNode(Node* pNode, Primitive* pPrimitive, int depth);
	static void ReleaseNode(Node* pNode);

	// 检查 射线 与 该节点下子树的所有 Primitive 有没有交点
	static Primitive* RayNodeIntersect(Node* pNode, Ray ray, Intersection& isect);

	Node* mRootNode = nullptr;
};

