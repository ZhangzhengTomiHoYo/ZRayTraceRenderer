#include "Disk.h"


Disk::Disk(SceneObject* pSceneObject, float radius) : Primitive(pSceneObject), mRadius(radius)
{
}

bool Disk::Intersect(Ray& ray, Intersection& isect) const
{
	Ray localRay = m_pSceneObejct->GetWorldtoObject() * ray;

	// 数学意义：检查分母是否为0
	// 几何意义：射线 z 轴的分量很小 所以近乎平行 z 轴 没有交点
	if (fabs(localRay.d.z) < 1e-6)
	{
		return false;
	}
	float t = -localRay.o.z / localRay.d.z;
	if (t < localRay.mint || t > localRay.maxt)
	{
		return false;
	}

	Vector3f p = localRay.o + t * localRay.d;

	// 取模大于半径 位于圆盘外 没有交点
	if (glm::length(p) > mRadius)
	{
		return false;
	}

	// 圆盘uv
	float phi = std::atan2f(p.y, p.x);
	if (phi < 0)
	{
		phi += 2.0f * PI;
	}

	isect.uv.x = phi * INV_PI * 0.5f;
	isect.uv.y = glm::length(p) / mRadius;

	isect.position = Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(p, 1.0));
	isect.normal = glm::normalize(Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(0,0,1,0)));
	isect.shadingNormal = isect.normal;
	isect.t = t;

	// dp/du
	Vector3f dpdu(-p.y, p.x, 0.0f);
	isect.tangent = m_pSceneObejct->GetObejctToWorld() * Vector4f(dpdu, 0.0f);
	isect.tangent = glm::normalize(isect.tangent);

	return true;
}

void Disk::Sample(Vector3f& p, Vector3f& normal, float& pdf) const
{
	Vector2f p2 = UniformSampleDisk(mRadius);
	p = Vector3f(p2.x, p2.y, 0.0f);

	// 局部转世界
	p = Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(p, 1.0f));
	normal = glm::normalize(Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(0.0f, 0.0f, 1.0f, 0.0f)));
	pdf = 1.0f / (PI * mRadius * mRadius);
}

AABB Disk::GetBoundingBox() const
{
	// 圆盘位于局部空间 z=0 的平面上 取外接正方形的四个点变换到世界空间
	const float r = mRadius;
	Vector3f corners[4] = {
		{-r, -r, 0}, {-r, r, 0}, {r, r, 0}, {r, -r, 0}
	};

	Matrix4x4 localToWorld = m_pSceneObejct->GetObejctToWorld();

	AABB aabb;

	for (const Vector3f& c : corners)
	{
		Vector3f w = Vector3f(localToWorld * Vector4f(c, 1.0f));
		aabb.min = glm::min(aabb.min, w);
		aabb.max = glm::max(aabb.max, w);
	}

	return aabb;
}

Vector3f Disk::GetCenter() const
{
	return Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(0, 0, 0, 1));
}

