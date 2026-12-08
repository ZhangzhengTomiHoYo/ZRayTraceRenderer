#include "Sphere.h"

Sphere::Sphere(SceneObject* pSceneObject, float R) : Primitive(pSceneObject), mRadius(R){}

bool Sphere::Intersect(Ray& ray, Intersection& isect) const
{
	Ray localRay = m_pSceneObejct->GetWorldtoObject() * ray;

	float A = glm::dot(localRay.d, localRay.d);
	float B = glm::dot(localRay.o, localRay.d) * 2.0f;
	float C = glm::dot(localRay.o, localRay.o) - mRadius * mRadius;

	float delta = B * B - 4 * A * C;

	if (delta < 0) return false;

	float sqrtDelta = sqrtf(delta);
	float t1 = (-B - sqrtDelta) / (2.0f * A);
	float t2 = (-B + sqrtDelta) / (2.0f * A);

	// 落在两边直接排除
	if (localRay.maxt < t1 || localRay.mint > t2) return false;

	// 先令t=t1 然后逐步排查
	float t = t1;
	if (t < localRay.mint)
	{
		t = t2;
		if (t > localRay.maxt)
		{
			return false;
		}
	}

	// 求交点
	Vector3f p = localRay.o + t * localRay.d;
	Vector3f n = glm::normalize(p);

	// 球体uv
	float theta = std::acosf(n.z);
	float phi = std::atan2f(p.y, p.x);  // [-pi,pi]
	if (phi < 0)
	{
		phi += 2 * PI; // (0, 2pi)
	}

	isect.uv.x = phi * INV_PI * 0.5f;
	isect.uv.y = theta * INV_PI;

	isect.position = Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(p, 1.0));
	isect.normal = glm::normalize(Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(n, 0.0)));
	isect.shadingNormal = isect.normal;
	isect.t = t;

	// dp/du
	Vector3f dpdu(-p.y, p.x, 0.0f);
	isect.tangent = m_pSceneObejct->GetObejctToWorld() * Vector4f(dpdu, 0.0f);
	isect.tangent = glm::normalize(isect.tangent);

	return true;
}

void Sphere::Sample(Vector3f& p, Vector3f& normal, float& pdf) const
{
	p = UniformSampleSphere();
	normal = p;
	p *= mRadius;

	// GetObejctToWorld 不带缩放
	p = Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(p, 1.0));
	normal = glm::normalize(Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(normal, 1.0)));
	// GetObejctToWorld 如果带缩放 这里会有点麻烦
	pdf = 1.0f / (4.0f * PI * mRadius * mRadius);
}

AABB Sphere::GetBoundingBox() const
{
	const float r = mRadius;
	Vector3f corners[8] = {
		{-r, -r, -r}, {r, -r, -r}, {r, -r, r}, {-r, -r, r},
		{-r, r, -r}, {r, r, -r}, {r, r, r}, {-r, r, r}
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

Vector3f Sphere::GetCenter() const
{
	return Vector3f(m_pSceneObejct->GetObejctToWorld() * Vector4f(0, 0, 0, 1));
}
