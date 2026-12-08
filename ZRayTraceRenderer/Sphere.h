#pragma once
#include "Ray.h"
#include "Primitive.h"


class Sphere : public Primitive
{
public:
	Sphere();
	Sphere(SceneObject* pSceneObject, float R);
	virtual bool Intersect(Ray& ray, Intersection& isect) const override;
	virtual void Sample(Vector3f& p, Vector3f& normal, float& pdf) const override;
	virtual AABB GetBoundingBox() const override;

	virtual Vector3f GetCenter() const override;

private:
	float mRadius;
};

