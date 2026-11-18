#define _CRT_SECURE_NO_WARNINGS

#include "SceneLoader.h"
#include "Scene.h"
#include "Disk.h"
#include "Sphere.h"
#include "Triangle.h"
#include "Light.h"
#include "Material.h"
#include "tinyxml2.h"
// 使用 tinyobj 的常规浮点解析，兼容当前 MSVC / C++20。
#define TINYOBJLOADER_DISABLE_FAST_FLOAT
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

// 解析 "x, y, z" 格式的字符串为 Vector3f
static Vector3f ParseVector3f(const char* str)
{
	Vector3f v(0.0f);
	if (!str) return v;

	if (std::sscanf(str, " %f , %f , %f", &v.x, &v.y, &v.z) != 3) {
		// 解析失败，可选择保持默认值或报错处理
		v = Vector3f(0.0f);
	}
	return v;
}

// 将str中的字符串解析成浮点数数组，读取顶点的位置和UV。
// 返回实际解析出来的浮点数个数，最多读取五个数。
static int ParseFloatArray(const char* str, float arr[])
{
	if (!str || !arr)
		return 0;

	int count = 0;
	const char* p = str;

	while (count < 5)
	{
		// 跳过分隔符（空白、逗号）
		while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',')
			++p;

		if (*p == '\0')
			break;

		char* pEnd = nullptr;
		float value = std::strtof(p, &pEnd);

		// 当前位置无法解析出数字，说明遇到非法字符，停止解析
		if (pEnd == p)
			break;

		arr[count++] = value;
		p = pEnd;
	}

	return count;
}

static void ParseVertex(const char* str, Vector3f& position, Vector2f& uv)
{
	float arr[5];
	int count = ParseFloatArray(str, arr);
	position.x = (count > 0) ? arr[0] : 0;
	position.y = (count > 1) ? arr[1] : 0;
	position.z = (count > 2) ? arr[2] : 0;
	uv.x = (count > 3) ? arr[3] : 0;
	uv.y = (count > 4) ? arr[4] : 0;
}

// 解析 "x, y" 格式的字符串为 Vector2f
static Vector2f ParseVector2f(const char* str)
{
	Vector2f v(0.0f);
	if (!str) return v;

	if (std::sscanf(str, " %f , %f", &v.x, &v.y) != 2) {
		// 解析失败，可选择保持默认值或报错处理
		v = Vector2f(0.0f);
	}
	return v;
}

static float GetChildFloat(tinyxml2::XMLElement* parent, const char* childName, float defaultVal)
{
	tinyxml2::XMLElement* child = parent->FirstChildElement(childName);
	if (child && child->GetText())
		return (float)atof(child->GetText());
	return defaultVal;
}

static const char* GetChildText(tinyxml2::XMLElement* parent, const char* childName)
{
	tinyxml2::XMLElement* child = parent->FirstChildElement(childName);
	if (child)
		return child->GetText();
	return nullptr;
}

// 读取 OBJ，将模型中的每个三角形创建到场景对象中。
static bool LoadMesh(SceneObject* pSceneObject, const std::string& meshFilePath)
{
	tinyobj::attrib_t attrib;
	std::vector<tinyobj::shape_t> shapes;
	std::vector<tinyobj::material_t> materials;

	std::string warn;
	std::string err;

	bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err,
		meshFilePath.c_str(), nullptr, true);

	if (!warn.empty())
		std::cout << warn << std::endl;

	if (!err.empty())
		std::cerr << err << std::endl;

	if (!ret)
		return false;

	bool hasTriangles = false;

	// 遍历模型中的所有 shape。
	for (size_t s = 0; s < shapes.size(); s++)
	{
		size_t index_offset = 0;

		// 遍历所有面，tinyobj 已将多边形拆分为三角形。
		for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++)
		{
			size_t fv = size_t(shapes[s].mesh.num_face_vertices[f]);
			if (fv != 3)
				return false;

			if (index_offset + fv > shapes[s].mesh.indices.size())
				return false;

			// 用来存储当前三角形面的三个顶点。
			Vector3f positions[3];
			Vector3f normals[3];
			Vector2f texcoords[3];

			// 每个角点分别使用位置、法线和 UV 索引。
			for (size_t v = 0; v < 3; v++)
			{
				tinyobj::index_t idx = shapes[s].mesh.indices[index_offset + v];

				if (idx.vertex_index < 0 || size_t(idx.vertex_index) >= attrib.vertices.size() / 3)
					return false;

				positions[v].x = attrib.vertices[3 * size_t(idx.vertex_index) + 0];
				positions[v].y = attrib.vertices[3 * size_t(idx.vertex_index) + 1];
				positions[v].z = attrib.vertices[3 * size_t(idx.vertex_index) + 2];

				// 没有顶点法线时使用零向量，由 Triangle 回退到面法线。
				normals[v] = Vector3f(0.0f);
				if (idx.normal_index >= 0)
				{
					if (size_t(idx.normal_index) >= attrib.normals.size() / 3)
						return false;

					normals[v].x = attrib.normals[3 * size_t(idx.normal_index) + 0];
					normals[v].y = attrib.normals[3 * size_t(idx.normal_index) + 1];
					normals[v].z = attrib.normals[3 * size_t(idx.normal_index) + 2];
				}

				// 没有纹理坐标时使用零 UV。
				texcoords[v] = Vector2f(0.0f);
				if (idx.texcoord_index >= 0)
				{
					if (size_t(idx.texcoord_index) >= attrib.texcoords.size() / 2)
						return false;

					texcoords[v].x = attrib.texcoords[2 * size_t(idx.texcoord_index) + 0];
					texcoords[v].y = attrib.texcoords[2 * size_t(idx.texcoord_index) + 1];
				}
			}
			index_offset += fv;

			pSceneObject->CreatePrimitive<Triangle>(positions, texcoords, normals);
			hasTriangles = true;
		}
	}

	return hasTriangles;
}

bool SceneLoader::LoadFile(const char* filename)
{
	mDocument.Clear();
	mFilePath.clear();
	if (!filename || !*filename)
		return false;

	if (mDocument.LoadFile(filename) != tinyxml2::XML_SUCCESS)
		return false;

	if (mDocument.FirstChildElement("Scene") == nullptr)
		return false;

	mFilePath = std::filesystem::absolute(filename).lexically_normal().string();
	return true;
}

bool SceneLoader::LoadCamera(Camera& camera, int W, int H) const
{
	if (W <= 0 || H <= 0)
		return false;

	tinyxml2::XMLElement* pRoot = mDocument.FirstChildElement("Scene");
	if (!pRoot)
		return false;

	// 解析 Camera
	tinyxml2::XMLElement* pCameraElem = pRoot->FirstChildElement("Camera");
	if (pCameraElem)
	{
		Vector3f position = ParseVector3f(GetChildText(pCameraElem, "Position"));
		Vector3f target = ParseVector3f(GetChildText(pCameraElem, "Target"));
		Vector3f up = ParseVector3f(GetChildText(pCameraElem, "Up"));
		float nearZ = GetChildFloat(pCameraElem, "NearZ", 0.1f);
		float farZ = GetChildFloat(pCameraElem, "FarZ", 1000.0f);
		float fovDeg = GetChildFloat(pCameraElem, "Fov", 45.0f);
		float fovRad = glm::radians(fovDeg);
		camera.Init(position, target, up, fovRad, nearZ, farZ, W, H);
	}

	return pCameraElem != nullptr;
}

bool SceneLoader::LoadMaterials(Scene& scene) const
{
	tinyxml2::XMLElement* pRoot = mDocument.FirstChildElement("Scene");
	if (!pRoot)
		return false;

	Scene* pScene = &scene;

	auto GetOrCreateTexture = [this, pScene](tinyxml2::XMLElement* pMatElem, const char* propertyName)->Texture* {
		std::string dirPath = std::filesystem::path(mFilePath).parent_path().string();
		const char* textureFileName = GetChildText(pMatElem, propertyName);
		if (textureFileName == nullptr)
			return nullptr;

		std::string textureFilePath = dirPath + "/texture/" + textureFileName;
		return pScene->GetOrCreateTexture(textureFilePath);
	};

	// 解析 Materials（必须在 SceneObjects 之前，以便后续按名字引用）
	tinyxml2::XMLElement* pMaterialsElem = pRoot->FirstChildElement("Materials");
	if (pMaterialsElem)
	{
		for (tinyxml2::XMLElement* pMatElem = pMaterialsElem->FirstChildElement("Material");
			pMatElem != nullptr;
			pMatElem = pMatElem->NextSiblingElement("Material"))
		{
			const char* nameText = GetChildText(pMatElem, "Name");
			const char* typeText = GetChildText(pMatElem, "Type");
			if (!nameText || !typeText)
				continue;

			std::string name = nameText;
			std::string type = typeText;

			Material* pMaterial = nullptr;

			if (type == "Lambert")
			{
				Color albedo = ParseVector3f(GetChildText(pMatElem, "Albedo"));
				Texture* pAlbedoMap = GetOrCreateTexture(pMatElem, "AlbedoMap");
				pMaterial = pScene->CreateMatrial<LambertMaterial>(name, albedo, pAlbedoMap);
			}
			// 后续可在此扩展更多材质类型
			else if (type == "ConductorSpecular")
			{
				Color eta = ParseVector3f(GetChildText(pMatElem, "Eta"));
				Color absorptionCoef = ParseVector3f(GetChildText(pMatElem, "AbsorptionCoef"));
				Color reflectionColor = ParseVector3f(GetChildText(pMatElem, "ReflectionColor"));
				pMaterial = pScene->CreateMatrial<ConductorSpecularMaterial>(name, eta, absorptionCoef, reflectionColor);
			}
			else if (type == "DielectricSpecular")
			{
				float eta = GetChildFloat(pMatElem, "Eta", 1.5f);
				Color transmissionColor = ParseVector3f(GetChildText(pMatElem, "TransmissionColor"));
				pMaterial = pScene->CreateMatrial<DielectrricSpecularMaterial>(name, eta, transmissionColor);
			}
			else if (type == "OrenNayar")
			{
				Color albedo = ParseVector3f(GetChildText(pMatElem, "Albedo"));
				Texture* pAlbedoMap = GetOrCreateTexture(pMatElem, "AlbedoMap");
				float roughness = GetChildFloat(pMatElem, "Sigma", 0.0f);
				pMaterial = pScene->CreateMatrial<OrenNayarMaterial>(name, albedo, pAlbedoMap, roughness);
			}
			else if (type == "TorranceSparrow")
			{
				float exponent = GetChildFloat(pMatElem, "Exponent", 1.0f);
				Color eta = ParseVector3f(GetChildText(pMatElem, "Eta"));
				Color absorptionCoef = ParseVector3f(GetChildText(pMatElem, "AbsorptionCoef"));
				Color reflectionColor = ParseVector3f(GetChildText(pMatElem, "ReflectionColor"));
				pMaterial = pScene->CreateMatrial<TorranceSparrowMaterial>(name, exponent, eta, absorptionCoef, reflectionColor);
			}
			else if (type == "CookTorrance")
			{
				Color albedo = ParseVector3f(GetChildText(pMatElem, "Albedo"));
				Texture* pAlbedoMap = GetOrCreateTexture(pMatElem, "AlbedoMap");
				float roughness = GetChildFloat(pMatElem, "Roughness", 1.0f);
				Texture* pRoughnessMap = GetOrCreateTexture(pMatElem, "RoughnessMap");
				float metallic = GetChildFloat(pMatElem, "Metallic", 0.0f);
				Texture* pMetallicMap = GetOrCreateTexture(pMatElem, "MetallicMap");
				pMaterial = pScene->CreateMatrial<CookTorranceMaterial>(name, albedo, pAlbedoMap,
					roughness, pRoughnessMap, metallic, pMetallicMap);
			}

			if (pMaterial)
			{
				// 读取法线贴图和BumpScale：
				pMaterial->SetNormalMap(GetOrCreateTexture(pMatElem, "NormalMap"));
				pMaterial->SetBumpScale(GetChildFloat(pMatElem, "BumpScale", 1.0f));
			}
		}
	}

	return true;
}

bool SceneLoader::LoadSceneObjects(Scene& scene) const
{
	tinyxml2::XMLElement* pRoot = mDocument.FirstChildElement("Scene");
	if (!pRoot)
		return false;

	Scene* pScene = &scene;

	// 解析 SceneObjects
	tinyxml2::XMLElement* pSceneObjectsElem = pRoot->FirstChildElement("SceneObjects");
	if (pSceneObjectsElem)
	{
		for (tinyxml2::XMLElement* pObjElem = pSceneObjectsElem->FirstChildElement("SceneObject");
			pObjElem != nullptr;
			pObjElem = pObjElem->NextSiblingElement("SceneObject"))
		{
			SceneObject* pSceneObject = nullptr;

			// 解析 Transform
			tinyxml2::XMLElement* pTransformElem = pObjElem->FirstChildElement("Transform");
			if (pTransformElem)
			{
				Vector3f position = ParseVector3f(GetChildText(pTransformElem, "Position"));
				Vector3f rotation = ParseVector3f(GetChildText(pTransformElem, "Rotation"));
				float scale = GetChildFloat(pTransformElem, "Scale", 1.0f);

				// rotation 从角度转弧度
				rotation = glm::radians(rotation);
				pSceneObject = pScene->CreateSceneObject(position, rotation, scale);
			}

			if (!pSceneObject)
				continue;

			// 解析 Material 引用（按材质名查找）
			const char* materialName = GetChildText(pObjElem, "Material");
			if (materialName)
			{
				const auto& materials = pScene->GetMaterials();
				auto it = materials.find(materialName);
				Material* pMaterial = it != materials.end() ? it->second : nullptr;
				if (pMaterial)
					pSceneObject->SetMaterial(pMaterial);
			}

			// 解析 Mesh，路径相对于 XML 所在目录。
			const char* meshName = GetChildText(pObjElem, "Mesh");
			if (meshName != nullptr)
			{
				std::string dirPath = std::filesystem::path(mFilePath).parent_path().string();
				std::string meshFilePath = dirPath + "/mesh/" + meshName;

				if (!LoadMesh(pSceneObject, meshFilePath))
					return false;
			}

			// 解析 Primitives
			tinyxml2::XMLElement* pPrimitivesElem = pObjElem->FirstChildElement("Primitives");
			if (pPrimitivesElem)
			{
				// Sphere
				for (tinyxml2::XMLElement* pElem = pPrimitivesElem->FirstChildElement("Sphere");
					pElem != nullptr;
					pElem = pElem->NextSiblingElement("Sphere"))
				{
					float radius = GetChildFloat(pElem, "Radius", 1.0f);
					pSceneObject->CreatePrimitive<Sphere>(radius);
				}

				// Disk
				for (tinyxml2::XMLElement* pElem = pPrimitivesElem->FirstChildElement("Disk");
					pElem != nullptr;
					pElem = pElem->NextSiblingElement("Disk"))
				{
					float radius = GetChildFloat(pElem, "Radius", 1.0f);
					pSceneObject->CreatePrimitive<Disk>(radius);
				}

				// Triangle
				for (tinyxml2::XMLElement* pElem = pPrimitivesElem->FirstChildElement("Triangle");
					pElem != nullptr;
					pElem = pElem->NextSiblingElement("Triangle"))
				{
					// 按顺序读取三个 Vertex
					tinyxml2::XMLElement* pV0 = pElem->FirstChildElement("Vertex");
					tinyxml2::XMLElement* pV1 = pV0 ? pV0->NextSiblingElement("Vertex") : nullptr;
					tinyxml2::XMLElement* pV2 = pV1 ? pV1->NextSiblingElement("Vertex") : nullptr;

					if (pV0 && pV1 && pV2)
					{
						Vector3f positions[3];
						Vector2f uvs[3];
						Vector3f normals[3] = {};

						ParseVertex(pV0->GetText(), positions[0], uvs[0]);
						ParseVertex(pV1->GetText(), positions[1], uvs[1]);
						ParseVertex(pV2->GetText(), positions[2], uvs[2]);
						pSceneObject->CreatePrimitive<Triangle>(positions, uvs, normals);
					}
				}
			}

			// 读取Emissive并设置
			const char* emissiveText = GetChildText(pObjElem, "Emissive");
			if (emissiveText)
			{
				Color emissive = ParseVector3f(emissiveText);
				pSceneObject->SetEmissive(emissive);
				if (emissive.r > 1e-5f || emissive.g > 1e-5f || emissive.b > 1e-6f)
				{
					pScene->CreateLight<AreaLight>(pSceneObject);
				}

			}
		}
	}

	return true;
}

bool SceneLoader::LoadLights(Scene& scene) const
{
	tinyxml2::XMLElement* pRoot = mDocument.FirstChildElement("Scene");
	if (!pRoot)
		return false;

	Scene* pScene = &scene;

	// 解析 Lights
	tinyxml2::XMLElement* pLightsElem = pRoot->FirstChildElement("Lights");
	if (pLightsElem)
	{
		// DirectionalLight
		for (tinyxml2::XMLElement* pElem = pLightsElem->FirstChildElement("DirectionalLight");
			pElem != nullptr;
			pElem = pElem->NextSiblingElement("DirectionalLight"))
		{
			Vector3f direction = ParseVector3f(GetChildText(pElem, "Direction"));
			Color    radiance  = ParseVector3f(GetChildText(pElem, "Radiance"));
			pScene->CreateLight<DirectionalLight>(direction, radiance);
		}

		// PointLight
		for (tinyxml2::XMLElement* pElem = pLightsElem->FirstChildElement("PointLight");
			pElem != nullptr;
			pElem = pElem->NextSiblingElement("PointLight"))
		{
			Vector3f position     = ParseVector3f(GetChildText(pElem, "Position"));
			Color    intensity    = ParseVector3f(GetChildText(pElem, "Intensity"));
			Vector3f attenuations = ParseVector3f(GetChildText(pElem, "Attenuations"));
			pScene->CreateLight<PointLight>(position, intensity, attenuations);
		}

		// SpotLight
		for (tinyxml2::XMLElement* pElem = pLightsElem->FirstChildElement("SpotLight");
			pElem != nullptr;
			pElem = pElem->NextSiblingElement("SpotLight"))
		{
			Vector3f position     = ParseVector3f(GetChildText(pElem, "Position"));
			Vector3f direction    = ParseVector3f(GetChildText(pElem, "Direction"));
			Color    intensity    = ParseVector3f(GetChildText(pElem, "Intensity"));
			float    innerAngle   = GetChildFloat(pElem, "InnerAngle", 0.0f);
			float    outerAngle   = GetChildFloat(pElem, "OuterAngle", 0.0f);
			Vector3f attenuations = ParseVector3f(GetChildText(pElem, "Attenuations"));

			// XML 中以"度"为单位，转换为弧度
			float innerRad = glm::radians(innerAngle);
			float outerRad = glm::radians(outerAngle);

			pScene->CreateLight<SpotLight>(position, direction, intensity, innerRad, outerRad, attenuations);
		}
	}

	return true;
}
