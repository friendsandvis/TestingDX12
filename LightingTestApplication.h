#pragma once
#include"DXUtils.h"
#include"DX12ApplicationManagerBase.h"
#include"DX12PSO.h"
#include"DX12RootSignature.h"
#include"AssetManager.h"
#include"DXCamera.h"
#include"CameraMovementManager.h"
using namespace DirectX;
#define NUMCUBESTORENDER 2
#define NUMPLANESTORENDER 1
class LightingTestApplication :public DX12ApplicationManagerBase
{
public:
	LightingTestApplication();
	~LightingTestApplication();
	void PreRenderUpdate()override;
	void Render()override;
	void IMGUIRenderAdditional() override;
	void ProcessWindowProcEvent(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)override;

protected:

	void InitExtras()override;

private:
	struct GeneralConstants
	{
		unsigned int usematerialtextures;
	};
	/*
	* when using materialtextures then ambient,diffuse & specular represent the factor to multiply in correcponding part's calculation;
	* normally it represents the resopective material peroperty.
	*/
	enum class LIGHTTYPE
	{
		POINTLIGHT = 0,
		SPOTLIGHT = 1,
		COUNT = 2
	};
	struct PointLight
	{
		XMFLOAT4 lightCol;
		XMFLOAT4 lightPos;
		XMFLOAT4 lightAttenuation; //x=constant,y=linear,z=quadratic w is unused
	};
	struct SpotLight
	{
		float coverageAngle; //coverage angle in degree
		XMFLOAT4 lightCol;
		XMFLOAT4 lightPos;
		XMFLOAT4 lightDir; //w is cut off cos of spotlight coverage angle
	};
	struct LocalLightData
	{
		XMFLOAT4 lightCol;
		XMFLOAT4 lightPos;//w holds type of light(0=pointlight,1=spotlight)
		XMFLOAT4 lightExtras;//point light attenuation or spotlight direction & cutoff in w
	};
	struct CubeInstanceData
	{
		XMMATRIX modelMat;
	};
	struct CustomMaterial
	{
		float usecustomMaterial = 0.0f;
		float useMaterialTextures = 0.0f;
		float specularValue = 32.0f;
		unsigned int lightingMode = static_cast<unsigned int>(LIGHTINGMODE::COMPLETELIGHTING_BASIC);
		XMFLOAT4 viewPos;
		XMFLOAT4 ambient;
		XMFLOAT4 diffuse;
		XMFLOAT4 specular;
	};
	//instancedataidx set before drawcall to find instancedata from buffer for draw itself
	struct GeneralData
	{
		XMFLOAT3 lightCol;
		float numLocallight;
		XMFLOAT3 lightDir;
		float usedirectionallight;
		float useInstanceData;
		float testlightType;
		float instanceDataidx;
		
	};
	struct DebugRenderData
	{
		XMFLOAT4 debugCol;
	};
	//alpha blending not used in this app yet.
	DX12PSO m_pso, m_pso_alphablending,m_pso_LightDebugDraw;
	Model m_planemodel;
	Model m_cubemodel_simpleTesting;
	Model m_cubemodel_simpleLight;
	Model lightAreaDebugModel[BACKBUFFERCOUNT];
	Model m_loadedmodel;
	CompoundModel m_loadedcompoundmodel;
	DXFPSCameraController m_maincameracontroller;
	bool m_Imgui_mousecontrol_camera;
	GeneralData m_generalOptions;
	DX12Buffer m_materialTexDatabuffer;
	DX12DESCHEAP m_SRVHeap;
	DXTexture* m_boxtextureDiffuse;
	DXTexture* m_boxtextureSpec;
	MaterialDataGPU m_boxMaterialGPUData;
	DX12Buffer m_localLightsBuffer;
	DX12Buffer m_testCubeInstanceDataBuffer;
	DX12Buffer m_CamConstBuffer_light_Place;
	DX12Buffer m_CamConstBuffer_light_Area;
	//one foreach frame maybe create a property in buffer itself for use in multiple places easily maybe a dx12 safe buffer for multiframe
	DX12Buffer m_CamConstBuffer_Object[BACKBUFFERCOUNT];
	std::vector<LocalLightData> m_localLights;
	std::vector<CubeInstanceData> m_instanceData;
	PointLight m_pointLightprimary;
	SpotLight m_spotLightprimary;
	bool m_useDirectionalLighting = true;
	bool m_localLightdatabufferNeedUpdate = true;
	LIGHTTYPE m_testLightType = LIGHTTYPE::POINTLIGHT;// here for now we are testing pointlight or spotlight at idx(0 & 1 respectively do take care of append order in locallight vector though
	void InitPSO();
	void UpdateLocalLightBufferData();
	void UpdateInstanceDataBuffer();
	void UpdateCamConstBufferForModel(Model& aModel,const CameraMatriciesData& camMatData,DX12Buffer& camConstBuffer);
	void UpdateCamConstBufferCommonModelMat(const CameraMatriciesData& camMatData,DX12Buffer& camConstBuffer,XMMATRIX modelMatrix);
	LocalLightData GetLocalLightDataFromSpotLight(const SpotLight& spotlight);
	LocalLightData GetLocalLightDataFromPointLight(const PointLight& pointlight);
	//its hardcoded hence can be directly resolved
	int GetLightIndexLocalLightBuffer(LIGHTTYPE lighttype);
	//build light area debug representation
	void GetLightAreaRepresentationVerticies(const SpotLight& spotLight, VertexVersion vertVersion, vector<VertexBase*>& outverticies);
	void BuildLightAreaRepresentationModel(const SpotLight& spotLight,Model& outModel);
	D3D12_ROOT_PARAMETER BuildBasicCameraDataRootConstantParameterCommon();
	CustomMaterial GetCustomMaterialDataDefault();
	void UpdateGeneralOptionsCommon(GeneralData& generalOptions);
};