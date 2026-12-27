#include"LightingTestApplication.h"
#include<random>
//only 1 model define to be active at a time
//#define USECONFERENCEROOMCOMPOUNDMODEL
#define USETESTBASICMODELCUBE
//#define USESPHONZAMODEL
//#define USEREVOLVERMODEL
//#define USECUBEMODEL
#define USECUSTOMMATERIALTEXTURE
#define RENDERLIGHTAREADEBUG
#define PLANEINSTANCEDATAIDX NUMCUBESTORENDER


LightingTestApplication::LightingTestApplication()
	:m_cubemodel_simpleTesting(ModelDataUploadMode::COPY),
	m_loadedmodel(ModelDataUploadMode::COPY),
	m_loadedcompoundmodel(ModelDataUploadMode::COPY),
	m_cubemodel_simpleLight(ModelDataUploadMode::COPY),
	m_boxtextureDiffuse(nullptr),
	m_boxtextureSpec(nullptr),
	m_planemodel(ModelDataUploadMode::COPY)
{
	m_boxMaterialGPUData.diffusetexidx = 0;
	m_boxMaterialGPUData.normaltexidx = 0;
	m_boxMaterialGPUData.roughnesstexidx = 0;
	m_maincameracontroller.SetCameratoControl(&m_maincamera);
	m_imguiAllowed = true;
	//since we are using imgui in this app so initially mouse movement is turned off
	m_Imgui_mousecontrol_camera = false;
	m_generalOptions.lightDir = XMFLOAT3(0.2f, 1.0f,0.3f);
	m_generalOptions.lightCol = XMFLOAT3(1.0f, 1.0f, 1.0f);
	m_generalOptions.numLocallight = static_cast<float>(m_localLights.size());
	m_generalOptions.usedirectionallight = (float)m_useDirectionalLighting;
	m_generalOptions.testlightType = static_cast<float>(m_testLightType);

	//default init primary point light
	{
		m_pointLightprimary.lightCol = XMFLOAT4(10.0f, 10.0f, 10.0f,3.0f);
		m_pointLightprimary.lightPos = XMFLOAT4(1.2f, 1.0f, 2.0f,4.0f);
		m_pointLightprimary.lightAttenuation = XMFLOAT4(1.0f, 0.7f, 1.8f, 0.0f);
	}
	//default init primary spot light
	{
		m_spotLightprimary.lightCol = XMFLOAT4(20.0f, 20.0f, 20.0f, 4.0f);
		m_spotLightprimary.lightPos = XMFLOAT4(0.0f, 2.0f, 1.0f, 0.0f);
		m_spotLightprimary.coverageAngle = 90.0f;
		m_spotLightprimary.lightDir = XMFLOAT4(0.0f, -2.0f, -1.0f, cos(XMConvertToRadians(m_spotLightprimary.coverageAngle)));
	}
}
LightingTestApplication::~LightingTestApplication()
{
	if (m_boxtextureDiffuse != nullptr)
	{
		delete m_boxtextureDiffuse;
	}
	if (m_boxtextureSpec != nullptr)
	{
		delete m_boxtextureSpec;
	}
}
void LightingTestApplication::PreRenderUpdate()
{
	m_maincameracontroller.AllowMouseMovementProcessing(m_Imgui_mousecontrol_camera);
	m_maincameracontroller.Update();
	DX12ApplicationManagerBase::PreRenderUpdate();
}

void LightingTestApplication::Render()
{
	//add plane for light testing.
	m_primarycmdlist.Reset(false, true, m_frameIdx);
	bool uploadModelTextureData = false;
#if defined(USESPHONZAMODEL) || defined(USEREVOLVERMODEL)
	uploadModelTextureData = true;
#endif //defined(USESPHONZAMODEL) || defined(USEREVOLVERMODEL)


	// update camera data  buffer common
	CameraMatriciesData camMatData = m_maincamera.GetMatData();
	XMMATRIX vpmat = m_maincamera.GetVP();
	UpdateCamConstBufferCommonModelMat(camMatData, m_CamConstBuffer_Object[m_frameIdx], XMMatrixIdentity());
	//UpdateCamConstBufferForModel(m_planemodel, camMatData, m_CamConstBuffer_Object);
	//upload compoundmodel textures over frames or all at once
	const bool loadModelTextureDataOverFrames = false;
	if (uploadModelTextureData)
	{
		if (loadModelTextureDataOverFrames)
		{
			m_loadedcompoundmodel.UploadCurrentFrameModelTextureData(m_creationdevice, m_primarycmdlist);
		}
		else
		{
			m_loadedcompoundmodel.UploadAllModelTextureData(m_creationdevice, m_primarycmdlist);
		}
	}
	//upload textures custom
#ifdef USECUSTOMMATERIALTEXTURE
	m_boxtextureDiffuse->UploadTexture(m_primarycmdlist);
	m_boxtextureSpec->UploadTexture(m_primarycmdlist);
#endif
	//update locallightbuffer forced per frame for quick test refresh content of local light buffer too
	{
		m_localLights.clear();
		m_localLights.push_back(GetLocalLightDataFromPointLight(m_pointLightprimary));
		m_localLights.push_back(GetLocalLightDataFromSpotLight(m_spotLightprimary));
		m_localLightdatabufferNeedUpdate = true;
		UpdateLocalLightBufferData();
	}
	//set rtv
	UINT currentbackbufferidx = m_swapchain.GetCurrentbackbufferIndex();
	D3D12_CPU_DESCRIPTOR_HANDLE rtvhandle = m_rtvdescheap.GetCPUHandleOffseted(currentbackbufferidx);
	D3D12_RESOURCE_BARRIER barrier = m_swapchain.TransitionBackBuffer(currentbackbufferidx, D3D12_RESOURCE_STATE_RENDER_TARGET);
	if (DXUtils::IsBarrierSafeToExecute(barrier))
	{
		m_primarycmdlist->ResourceBarrier(1, &barrier);
	}
	D3D12_CPU_DESCRIPTOR_HANDLE dsvhandle = m_dsvdescheap.GetCPUHandlefromstart();
	m_primarycmdlist->SetPipelineState(m_pso.GetPSO());
	m_primarycmdlist->SetGraphicsRootSignature(m_pso.GetRootSignature());
	//XMMATRIX mvp = m_maincamera.GetMVP();
	XMMATRIX orthoproj = XMMatrixOrthographicLH(2.0f, 2.0f, -1.0f, 1.0f);
	XMMATRIX model = XMMatrixIdentity();
	XMMATRIX mvp = XMMatrixMultiply(model, orthoproj);
	m_primarycmdlist->OMSetRenderTargets(1, &rtvhandle, FALSE, &dsvhandle);
	float clearvalue[4] = { 0.0f,0.1f,0.25f,1.0f };
	ClearBackBuffer(currentbackbufferidx, m_primarycmdlist, clearvalue);
	m_primarycmdlist->ClearDepthStencilView(dsvhandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
	{
		m_primarycmdlist->IASetPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY::D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);


	}

	{
		D3D12_VIEWPORT aviewport = GetViewport();

		D3D12_RECT ascissorrect = GetScissorRect();
		m_primarycmdlist->RSSetViewports(1, &aviewport);
		m_primarycmdlist->RSSetScissorRects(1, &ascissorrect);
	}
	//a specialized way to test out model's material(diffuse textures) 
	if (m_loadedcompoundmodel.SupportMaterial())
	{
		DX12DESCHEAP& loadedcompoundmodelmatsrvheap = m_loadedcompoundmodel.GetResourceviewHeap();
		ID3D12DescriptorHeap* heapstoset[1] = { loadedcompoundmodelmatsrvheap.GetDescHeap() };
		m_primarycmdlist->SetDescriptorHeaps(1, heapstoset);
		m_primarycmdlist->SetGraphicsRootDescriptorTable(1, loadedcompoundmodelmatsrvheap.GetGPUHandleOffseted(0));
	}
	
	//------------------------------- draw test light representing cube using same PSO for now
	{
		PIXBeginEvent(m_primarycmdlist.GetcmdList(), 0, L"Draw Light Representation");
		//m_primarycmdlist->SetPipelineState(m_pso.GetPSO());
		//m_primarycmdlist->SetGraphicsRootSignature(m_pso.GetRootSignature());
		//setup position and scale first then render with right shader properties.
		XMFLOAT4 simplelightCube_scale = { 0.25f,0.25,0.25f,1.0f };
		XMFLOAT4 simplelightCube_rotationAxis = { 1.0f,0.0,0.0f,1.0f };

		XMFLOAT4 simplelightCube_translate;
		if(m_testLightType== LIGHTTYPE::POINTLIGHT)
			simplelightCube_translate  = { m_pointLightprimary.lightPos.x,m_pointLightprimary.lightPos.y,m_pointLightprimary.lightPos.z,1.0f };
		else if (m_testLightType == LIGHTTYPE::SPOTLIGHT)
		{
			simplelightCube_translate = { m_spotLightprimary.lightPos.x, m_spotLightprimary.lightPos.y, m_spotLightprimary.lightPos.z, 1.0f };
		}
		m_cubemodel_simpleLight.SetTransformation(simplelightCube_scale, simplelightCube_rotationAxis, 0.0f, simplelightCube_translate);
		{
			CustomMaterial customMaterialsimplelight_cube = {};
			customMaterialsimplelight_cube.ambient = { m_pointLightprimary.lightCol.x,m_pointLightprimary.lightCol.y,m_pointLightprimary.lightCol.z,1.0f };//light colour here
			customMaterialsimplelight_cube.usecustomMaterial = 1.0f;
			customMaterialsimplelight_cube.lightingMode = static_cast<unsigned int>(LIGHTINGMODE::ALBEDOONLY);
			DirectX::XMStoreFloat4(&customMaterialsimplelight_cube.viewPos, m_maincamera.GetCamPos());
			m_primarycmdlist->SetGraphicsRoot32BitConstants(3, sizeof(customMaterialsimplelight_cube) / 4, &customMaterialsimplelight_cube, 0);
			//light properties directly passed to material & used representation cube transform
		}
		UpdateCamConstBufferForModel(m_cubemodel_simpleLight, camMatData, m_CamConstBuffer_light_Place);
		m_primarycmdlist->SetGraphicsRootConstantBufferView(0, m_CamConstBuffer_light_Place.GetResource()->GetGPUVirtualAddress());
		//m_cubemodel_simpleLight.Draw(m_primarycmdlist, vpmat, 0, 2, false, false, true);
		PIXEndEvent(m_primarycmdlist.GetcmdList());
	}
	//-------------------------------draw light area debug
	//create light area debug model based on light type being used:-
	  {
		XMFLOAT4 simplelightCube_scale = { 0.35f,0.35,0.35f,1.0f };
		XMFLOAT4 simplelightCube_rotationAxis = { 1.0f,0.0f,0.0f,1.0f };
		XMFLOAT4 simplelightCube_translate = {0.0f,0.0f,0.0f,1.0f};
		if (m_testLightType == LIGHTTYPE::POINTLIGHT)
			simplelightCube_translate = { m_pointLightprimary.lightPos.x,m_pointLightprimary.lightPos.y,m_pointLightprimary.lightPos.z,1.0f };
		else if (m_testLightType == LIGHTTYPE::SPOTLIGHT)
		{
			BuildLightAreaRepresentationModel(m_spotLightprimary, lightAreaDebugModel[m_frameIdx]);
			simplelightCube_translate = { m_spotLightprimary.lightPos.x, m_spotLightprimary.lightPos.y, m_spotLightprimary.lightPos.z, 1.0f };
		}
		m_cubemodel_simpleLight.SetTransformation(simplelightCube_scale, simplelightCube_rotationAxis, 0.0f, simplelightCube_translate);
		//---pso  change to debug
		m_primarycmdlist->SetPipelineState(m_pso_LightDebugDraw.GetPSO());
		m_primarycmdlist->SetGraphicsRootSignature(m_pso_LightDebugDraw.GetRootSignature());
		{
			D3D12_VIEWPORT aviewport = GetViewport();

			D3D12_RECT ascissorrect = GetScissorRect();
		}
		//draw lightcubeas above for quick test light debug pso
		{
			PIXBeginEvent(m_primarycmdlist.GetcmdList(), 0, L"Draw Light Area Debug");
			DebugRenderData debugRenderData = {};
			debugRenderData.debugCol = XMFLOAT4(0.0f,1.0f,0.0f,1.0f);
			m_primarycmdlist->SetGraphicsRoot32BitConstants(1, sizeof(debugRenderData) / 4, &debugRenderData, 0);
			//draw main light place representation
			UpdateCamConstBufferForModel(m_cubemodel_simpleLight, camMatData, m_CamConstBuffer_light_Place);
			m_primarycmdlist->SetGraphicsRootConstantBufferView(0, m_CamConstBuffer_light_Place.GetResource()->GetGPUVirtualAddress());
			//m_cubemodel_simpleLight.Draw(m_primarycmdlist, vpmat, 0, 2, false, false);
			//draw light area of effect representation only for spot light to test
			if(m_testLightType == LIGHTTYPE::SPOTLIGHT)
			{
				/* this one is not constructed properly so do not render for now
				UpdateCamConstBufferForModel(lightAreaDebugModel[m_frameIdx], camMatData, m_CamConstBuffer_light_Area);
				m_primarycmdlist->SetGraphicsRootConstantBufferView(0, m_CamConstBuffer_light_Area.GetResource()->GetGPUVirtualAddress());
				lightAreaDebugModel[m_frameIdx].Draw(m_primarycmdlist, vpmat, 0, 2, false, false);
				*/
			}
			PIXEndEvent(m_primarycmdlist.GetcmdList());
		}
	}
	//-------------------------------draw objects and meshes for test
	PIXBeginEvent(m_primarycmdlist.GetcmdList(), 0, L"Draw Meshes To Light");
	m_primarycmdlist->SetPipelineState(m_pso.GetPSO());
	m_primarycmdlist->SetGraphicsRootSignature(m_pso.GetRootSignature());
	CustomMaterial customMaterial = {};
	customMaterial.usecustomMaterial = 0.0f;
#ifdef USETESTBASICMODELCUBE
	customMaterial.usecustomMaterial = 1.0f;
	customMaterial.lightingMode = static_cast<unsigned int>(LIGHTINGMODE::COMPLETELIGHTING_BASIC);
#endif // USETESTBASICMODELCUBE

#ifdef USECUSTOMMATERIALTEXTURE
	customMaterial.ambient = XMFLOAT4(0.2f, 0.2f, 0.2f, 1.0f);//XMFLOAT4(1.0f, 0.5f, 0.31f, 1.0f);
	customMaterial.diffuse = XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);
	customMaterial.specular = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	customMaterial.specularValue = 32.0f;
	customMaterial.useMaterialTextures = 1.0f;

#else
	customMaterial.ambient = XMFLOAT4(1.0f, 0.5f, 0.31f, 1.0f);
	customMaterial.diffuse = XMFLOAT4(1.0f, 0.5f, 0.31f, 1.0f);
	customMaterial.specular = XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);
	customMaterial.specularValue = 64.0f;
	customMaterial.useMaterialTextures = 0.0f;
#endif // USECUSTOMMATERIALTEXTURE

	
	DirectX::XMStoreFloat4(&customMaterial.viewPos, m_maincamera.GetCamPos());
	m_primarycmdlist->SetGraphicsRoot32BitConstants(3, sizeof(customMaterial) / 4, &customMaterial, 0);
	m_primarycmdlist->SetGraphicsRoot32BitConstants(4, sizeof(m_generalOptions) / 4, &m_generalOptions, 0);
#ifdef USETESTBASICMODELCUBE
	{
		//set custom texture material table and heaps for same
		DX12DESCHEAP& custommatsrvheap = m_SRVHeap;
		ID3D12DescriptorHeap* heapstoset[1] = { custommatsrvheap.GetDescHeap() };
		m_primarycmdlist->SetDescriptorHeaps(1, heapstoset);
		m_primarycmdlist->SetGraphicsRootDescriptorTable(1, custommatsrvheap.GetGPUHandleOffseted(0));
		//customMaterial constants for texture based material use
		Model::MaterialConstants modelcustomMaterialConstants = {};
		modelcustomMaterialConstants.texsrvidx = 0;
		m_primarycmdlist->SetGraphicsRoot32BitConstants(2, sizeof(modelcustomMaterialConstants) / 4, &modelcustomMaterialConstants, 0);
		
	}
	/* {
		//rendering multiple cubes instanced render
		UpdateCamConstBufferForModel(m_cubemodel_simpleTesting, camMatData, m_CamConstBuffer_Object);
		m_primarycmdlist->SetGraphicsRootConstantBufferView(0, m_CamConstBuffer_Object[m_frameIdx].GetResource()->GetGPUVirtualAddress());
		m_cubemodel_simpleTesting.Draw(m_primarycmdlist, camMatData, 0, 2, false, false, true, NUMCUBESTORENDER);
			//general app options set and passed
		{
			m_generalOptions.useInstanceData = 1.0f;
			m_primarycmdlist->SetGraphicsRoot32BitConstants(4, sizeof(m_generalOptions) / 4, &m_generalOptions, 0);
		}
	}*/
	//setup generaldata and draw plane here
	{
		/*m_generalOptions.useInstanceData = 1.0f;
		//total instance data count = NUMCUBESTORENDER + 1 plane has it at last hence use NUMCUBESTORENDER asindex
		m_generalOptions.instanceDataidx = static_cast<float>(PLANEINSTANCEDATAIDX);
		m_generalOptions.usedirectionallight = m_useDirectionalLighting;
		m_generalOptions.testlightType = static_cast<float>(m_testLightType);*/
		UpdateGeneralOptionsCommon(m_generalOptions);
		//total instance data count = NUMCUBESTORENDER + 1 plane has it at last hence use NUMCUBESTORENDER asindex
		m_generalOptions.instanceDataidx = static_cast<float>(PLANEINSTANCEDATAIDX);
		m_primarycmdlist->SetGraphicsRoot32BitConstants(4, sizeof(m_generalOptions) / 4, &m_generalOptions, 0);
		//set cusrtommat data for plane
		{
			CustomMaterial customMaterialplane = GetCustomMaterialDataDefault();
			customMaterialplane.usecustomMaterial = 1.0f;
			customMaterialplane.useMaterialTextures = 0.0f;
			m_primarycmdlist->SetGraphicsRoot32BitConstants(3, sizeof(customMaterialplane) / 4, &customMaterialplane, 0);

		}
		//render planes
		{
			//do not care about plane's internal model mat as we use instance data this just allows passing cam mats via cbv bubber set hence do not need to allow set constants in draw call
			//why use samebuffer again in each frame for update not good option
			//UpdateCamConstBufferForModel(m_planemodel, camMatData, m_CamConstBuffer_Object);
			m_primarycmdlist->SetGraphicsRootConstantBufferView(0, m_CamConstBuffer_Object[m_frameIdx].GetResource()->GetGPUVirtualAddress());
			m_planemodel.Draw(m_primarycmdlist, camMatData, 0, 2, false, false, true, NUMPLANESTORENDER);
		}
	}
	PIXEndEvent(m_primarycmdlist.GetcmdList());
	DXASSERT(m_primarycmdlist->Close())
		BasicRender();
	return;
#endif
	//we draw opaque non opaque with diffrent [pso only if compound model supports nonopaque otherwise all rendered by default pso.
	if (m_loadedcompoundmodel.SupportNonOpaqueMaterial())
	{
		//draw opaque models only with opaque pso and switch to alpha blending pso to render non opaque data
		m_loadedcompoundmodel.Draw(m_primarycmdlist, vpmat, 0, 2, true, false);
		m_primarycmdlist->SetPipelineState(m_pso_alphablending.GetPSO());
		m_primarycmdlist->SetGraphicsRootSignature(m_pso_alphablending.GetRootSignature());
		m_loadedcompoundmodel.Draw(m_primarycmdlist, vpmat, 0, 2, false, true);
	}
	else
	{
		m_loadedcompoundmodel.Draw(m_primarycmdlist, vpmat, 0, 2, true, true);
	}
	PIXEndEvent(m_primarycmdlist.GetcmdList());
	DXASSERT(m_primarycmdlist->Close())
		BasicRender();
}

void LightingTestApplication::InitExtras()
{
	// local light init
	{
		m_localLights.push_back(GetLocalLightDataFromPointLight(m_pointLightprimary));
		m_localLights.push_back(GetLocalLightDataFromSpotLight(m_spotLightprimary));
	}
	//init instance data
	const bool RandomizeInstancePos = false;
	const bool RandomizeInstanceRotAngle = false;
	{
		std::mt19937 randGenerator;
		uniform_real_distribution<float> floatDist_rotAngle(0.0f, 90.0f);
		uniform_real_distribution<float> floatDist_rotAxis(0.0f, 100.0f);
		uniform_real_distribution<float> floatDist_posY(0.0f, 20.0f);
		XMVECTOR instancePosPredefined[NUMCUBESTORENDER];
		instancePosPredefined[0] = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
		instancePosPredefined[1] = XMVectorSet(-10.0f, 0.0f, 0.0f, 1.0f);
		//3 instance data pushed total numcubes + 1 custom for plane
		const int numinstancedata = NUMCUBESTORENDER + 1;
		for (int i = 0; i < numinstancedata; i++)
		{
			if (i == PLANEINSTANCEDATAIDX)
			{
				CubeInstanceData instancedataempty;
				m_instanceData.push_back(instancedataempty);
				continue;
			}
			CubeInstanceData instanceData{};
			XMVECTOR instanceData_rotAxis{ floatDist_rotAxis(randGenerator),floatDist_rotAxis(randGenerator),floatDist_rotAxis(randGenerator) };
			float instanceData_rotAngle = (RandomizeInstanceRotAngle) ? floatDist_rotAngle(randGenerator) : 0.0f;
			XMVECTOR instanceData_position = (RandomizeInstancePos) ? XMVectorSet(0.0f, floatDist_posY(randGenerator), 0.0f, 1.0f) : instancePosPredefined[i];
			instanceData.modelMat = DXUtils::GetTransformationMatrix(1.0f, instanceData_rotAxis, instanceData_rotAngle, instanceData_position);
			m_instanceData.push_back(instanceData);
		}
		//for test plane 0 render with a custom test transform pushed at last
		{
			CubeInstanceData instanceData{};
			XMVECTOR instanceData_rotAxis{ 1.0f,0.0f,0.0f };
			float instanceData_rotAngle = 90.0f;
			XMVECTOR instanceData_position = { 0.0f,0.0f,-20.0f,1.0f };
			instanceData.modelMat = DXUtils::GetTransformationMatrix(500.0f, instanceData_rotAxis, instanceData_rotAngle, instanceData_position);
			//extrainstance data for plane
			m_instanceData[PLANEINSTANCEDATAIDX] = (instanceData);
		}
	}
	//texture map material custom
	{
		//the resource heap
		UINT actualSRVtoallocate = 5;// 1 texmat data 1 for locallight data buffer, 1 for testcube instance data and 2 tex(forming unbound tex views
		D3D12_DESCRIPTOR_HEAP_DESC texsrvheapdesc = {};
		texsrvheapdesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE::D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
		texsrvheapdesc.NumDescriptors = actualSRVtoallocate;
		texsrvheapdesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAGS::D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
		m_SRVHeap.Init(texsrvheapdesc, m_creationdevice);
#ifdef USECUSTOMMATERIALTEXTURE
		{
			//custom texture init
			m_boxtextureDiffuse = new DXTexture(L"boxdiffuse.png");
			{
				wstring texpath = L"textures/lightingtest/";
				wstring texfullpath = texpath + m_boxtextureDiffuse->GetExternalTextureFileName();
				DXTexManager::LoadTexture(texfullpath.c_str(), m_boxtextureDiffuse->GetDXImageData(), true);
			}
			{
				//init and create srv for tex
				m_boxtextureDiffuse->Init(m_creationdevice);
				D3D12_SHADER_RESOURCE_VIEW_DESC srvdesc = {};
				srvdesc.Texture2D.MipLevels = m_boxtextureDiffuse->GetTotalMipCount();
				srvdesc.Format = m_boxtextureDiffuse->GetDXImageData().m_imagemetadata.format;
				srvdesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				srvdesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
				m_boxtextureDiffuse->CreateSRV(m_creationdevice, srvdesc, m_SRVHeap.GetCPUHandleOffseted(3));
				m_boxMaterialGPUData.diffusetexidx = 0;
			}
			m_boxtextureSpec = new DXTexture(L"boxspec.png");
			{
				wstring texpath = L"textures/lightingtest/";
				wstring texfullpath = texpath + m_boxtextureSpec->GetExternalTextureFileName();
				DXTexManager::LoadTexture(texfullpath.c_str(), m_boxtextureSpec->GetDXImageData(), true);
			}
			{
				//init and create srv for tex
				m_boxtextureSpec->Init(m_creationdevice);
				D3D12_SHADER_RESOURCE_VIEW_DESC srvdesc = {};
				srvdesc.Texture2D.MipLevels = m_boxtextureSpec->GetTotalMipCount();
				srvdesc.Format = m_boxtextureSpec->GetDXImageData().m_imagemetadata.format;
				srvdesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				srvdesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
				m_boxtextureSpec->CreateSRV(m_creationdevice, srvdesc, m_SRVHeap.GetCPUHandleOffseted(4));
				m_boxMaterialGPUData.roughnesstexidx = 1;
			}
		}
#endif
		//the tex data buffer
		DX12ResourceCreationProperties materialtexdataBufferprops;
		DX12Buffer::InitResourceCreationProperties(materialtexdataBufferprops);
		//just 1 matdata block here
		materialtexdataBufferprops.resdesc.Width = sizeof(MaterialDataGPU) * 1;
		materialtexdataBufferprops.resheapprop.Type = D3D12_HEAP_TYPE_UPLOAD;
		m_materialTexDatabuffer.Init(m_creationdevice, materialtexdataBufferprops, ResourceCreationMode::COMMITED);
		m_materialTexDatabuffer.SetName(L"custommaterialtablebuffer");
		//cam const data buffer
		DX12ResourceCreationProperties camConstDataBufferProps;
		DX12Buffer::InitResourceCreationProperties(camConstDataBufferProps);
		//2 cam const block here 1 for light area rendering another for light place represent.
		camConstDataBufferProps.resdesc.Width = sizeof(ShaderTransformConstants_GeneralComplete) * 1;
		camConstDataBufferProps.resheapprop.Type = D3D12_HEAP_TYPE_UPLOAD;
		//---light place debug represent
		m_CamConstBuffer_light_Place.Init(m_creationdevice, camConstDataBufferProps, ResourceCreationMode::COMMITED);
		m_CamConstBuffer_light_Place.SetName(L"camConstdatabuffer_Light_Place");
		//---light area debug represent
		m_CamConstBuffer_light_Area.Init(m_creationdevice, camConstDataBufferProps, ResourceCreationMode::COMMITED);
		m_CamConstBuffer_light_Area.SetName(L"camConstdatabuffer_Light_Area");
		//creatinng buffer for each frame as it updates per frame
		for (unsigned int i = 0; i < BACKBUFFERCOUNT; i++)
		{
			m_CamConstBuffer_Object[i].Init(m_creationdevice, camConstDataBufferProps, ResourceCreationMode::COMMITED);
			m_CamConstBuffer_Object[i].SetName(L"camConstdatabuffer_Object");
			//create material table srv in the heap created
			{
				D3D12_SHADER_RESOURCE_VIEW_DESC materialtablebuffersrvdesc = {};
				materialtablebuffersrvdesc.ViewDimension = D3D12_SRV_DIMENSION::D3D12_SRV_DIMENSION_BUFFER;
				materialtablebuffersrvdesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				materialtablebuffersrvdesc.Format = DXGI_FORMAT::DXGI_FORMAT_UNKNOWN;
				materialtablebuffersrvdesc.Buffer.FirstElement = 0;
				materialtablebuffersrvdesc.Buffer.NumElements = static_cast<UINT>(1);
				materialtablebuffersrvdesc.Buffer.StructureByteStride = sizeof(MaterialDataGPU);
				m_materialTexDatabuffer.CreateSRV(m_creationdevice, materialtablebuffersrvdesc, m_SRVHeap.GetCPUHandleOffseted(0));

			}
			{
				//upload box custom gpu data
				BufferMapParams mattablewriteparams = {};
				mattablewriteparams.range.Begin = 0;
				mattablewriteparams.range.End = m_materialTexDatabuffer.GetSize();
				void* mattablebuffmapped = m_materialTexDatabuffer.Map(mattablewriteparams);
				memcpy(mattablebuffmapped, &m_boxMaterialGPUData, m_materialTexDatabuffer.GetSize());
				m_materialTexDatabuffer.UnMap(mattablewriteparams);
			}
			//locallight data buffer
			DX12ResourceCreationProperties locallightDataBufferProps;
			DX12Buffer::InitResourceCreationProperties(locallightDataBufferProps);
			//restriction for this test app to just use each type of light
			assert(m_localLights.size() == static_cast<size_t>(LIGHTTYPE::COUNT));
			locallightDataBufferProps.resdesc.Width = sizeof(LocalLightData) * static_cast<UINT64>(m_localLights.size());
			locallightDataBufferProps.resheapprop.Type = D3D12_HEAP_TYPE_UPLOAD;
			m_localLightsBuffer.Init(m_creationdevice, locallightDataBufferProps, ResourceCreationMode::COMMITED);
			m_localLightsBuffer.SetName(L"locallightdatabuffer");
			//instance data buffer
			DX12ResourceCreationProperties instanceDataBufferProps;
			DX12Buffer::InitResourceCreationProperties(instanceDataBufferProps);
			instanceDataBufferProps.resdesc.Width = sizeof(CubeInstanceData) * static_cast<UINT64>(m_instanceData.size());
			instanceDataBufferProps.resheapprop.Type = D3D12_HEAP_TYPE_UPLOAD;
			m_testCubeInstanceDataBuffer.Init(m_creationdevice, instanceDataBufferProps, ResourceCreationMode::COMMITED);
			m_testCubeInstanceDataBuffer.SetName(L"testCubeInstanceDataBufffer");
			//create local light data  buffer srv in the heap created
			{
				D3D12_SHADER_RESOURCE_VIEW_DESC locallightbuffersrvdesc = {};
				locallightbuffersrvdesc.ViewDimension = D3D12_SRV_DIMENSION::D3D12_SRV_DIMENSION_BUFFER;
				locallightbuffersrvdesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				locallightbuffersrvdesc.Format = DXGI_FORMAT::DXGI_FORMAT_UNKNOWN;
				locallightbuffersrvdesc.Buffer.FirstElement = 0;
				locallightbuffersrvdesc.Buffer.NumElements = static_cast<UINT>(m_localLights.size());
				locallightbuffersrvdesc.Buffer.StructureByteStride = sizeof(PointLight);
				m_localLightsBuffer.CreateSRV(m_creationdevice, locallightbuffersrvdesc, m_SRVHeap.GetCPUHandleOffseted(1));

			}
			m_localLightdatabufferNeedUpdate = true;
			UpdateLocalLightBufferData();
			//create instance data  buffer srv in the heap created
			{
				D3D12_SHADER_RESOURCE_VIEW_DESC instancebufferSRVdesc = {};
				instancebufferSRVdesc.ViewDimension = D3D12_SRV_DIMENSION::D3D12_SRV_DIMENSION_BUFFER;
				instancebufferSRVdesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				instancebufferSRVdesc.Format = DXGI_FORMAT::DXGI_FORMAT_UNKNOWN;
				instancebufferSRVdesc.Buffer.FirstElement = 0;
				instancebufferSRVdesc.Buffer.NumElements = static_cast<UINT>(m_instanceData.size());//NUMCUBESTORENDER;
				instancebufferSRVdesc.Buffer.StructureByteStride = sizeof(CubeInstanceData);
				m_testCubeInstanceDataBuffer.CreateSRV(m_creationdevice, instancebufferSRVdesc, m_SRVHeap.GetCPUHandleOffseted(2));

			}

		}
		BasicModelManager::LoadModel(m_creationdevice, "models/cube.dae", m_loadedmodel, VERTEXVERSION2);
#ifdef USECONFERENCEROOMCOMPOUNDMODEL
		float scalefactor = 0.01f;
		XMMATRIX scalemat = XMMatrixScalingFromVector(XMVectorSet(scalefactor, scalefactor, scalefactor, 1.0f));
		BasicModelManager::LoadModel(m_creationdevice, "models/conference.obj", m_loadedcompoundmodel, VERTEXVERSION2);
		m_loadedcompoundmodel.Extratransform(scalemat);
#endif // USECONFERENCEROOMCOMPOUNDMODEL


#if defined(USESPHONZAMODEL)
		float scalefactor = 1.0f;
		XMMATRIX scalemat = XMMatrixScalingFromVector(XMVectorSet(scalefactor, scalefactor, scalefactor, 1.0f));
		BasicModelManager::LoadModel(m_creationdevice, "models/Sponza.gltf", m_loadedcompoundmodel, VERTEXVERSION3, L"textures/modeltextures/sponza/", true);
#endif//defined(USESPHONZAMODEL)
#ifdef USECUBEMODEL
		BasicModelManager::LoadModel(m_creationdevice, "models/cubes2.dae", m_loadedcompoundmodel, VERTEXVERSION2);
#endif // USECUBEMODEL
#if defined(USEREVOLVERMODEL)
		float scalefactor = 0.15f;
		XMMATRIX scalemat = XMMatrixScalingFromVector(XMVectorSet(scalefactor, scalefactor, scalefactor, 1.0f));
		BasicModelManager::LoadModel(m_creationdevice, "models/revolver/scene.gltf", m_loadedcompoundmodel, VERTEXVERSION3, L"textures/modeltextures/revolver/", true);
		//revolver model has albedo as png but it is not expected to be rendered by alphablending.
		m_loadedcompoundmodel.m_supportNonOpaqueMaterial = false;

		m_loadedcompoundmodel.Extratransform(scalemat);
#endif//defined(USEREVOLVERMODEL)



		BasicModelManager::InitPlaneModel(m_creationdevice, m_planemodel, VertexVersion::VERTEXVERSION3);
		BasicModelManager::InitCubeModel(m_creationdevice, m_cubemodel_simpleTesting, VertexVersion::VERTEXVERSION3);
		Model::MaterialConstants cubeMaterialConstants = m_cubemodel_simpleTesting.GetMaterialConstants();
		cubeMaterialConstants.texsrvidx = 0;//arbatary unused for test cube model.
		m_cubemodel_simpleTesting.SetMaterialConstants(cubeMaterialConstants);
		//simple light representation cube
		BasicModelManager::InitCubeModel(m_creationdevice, m_cubemodel_simpleLight, VertexVersion::VERTEXVERSION3);
		Model::MaterialConstants SimplelightcubeMaterialConstants = m_cubemodel_simpleLight.GetMaterialConstants();
		SimplelightcubeMaterialConstants.texsrvidx = 0;//arbatary unused for simplelight cube model.
		m_cubemodel_simpleLight.SetMaterialConstants(SimplelightcubeMaterialConstants);
		InitPSO();
		m_cubemodel_simpleTesting.UploadModelDatatoBuffers();
		m_loadedmodel.UploadModelDatatoBuffers();
		m_loadedcompoundmodel.UploadModelDatatoBuffers();
		m_cubemodel_simpleLight.UploadModelDatatoBuffers();
		m_planemodel.UploadModelDatatoBuffers();

		m_uploadcommandlist.Reset();
		m_loadedmodel.UploadModelDatatoGPUBuffers(m_uploadcommandlist);
		//m_loadedcompoundmodel.UploadModelDataDefaultTexture(m_uploadcommandlist);
		m_loadedcompoundmodel.UploadData(m_uploadcommandlist);
		//m_loadedcompoundmodel.UploadModelTextureData(m_uploadcommandlist);
		m_cubemodel_simpleTesting.UploadModelDatatoGPUBuffers(m_uploadcommandlist);
		m_cubemodel_simpleLight.UploadModelDatatoGPUBuffers(m_uploadcommandlist);
		m_planemodel.UploadModelDatatoGPUBuffers(m_uploadcommandlist);
		DXASSERT(m_uploadcommandlist->Close());
		//upload instance data
		UpdateInstanceDataBuffer();
	}
}

void LightingTestApplication::InitPSO()
{
	vector<D3D12_INPUT_ELEMENT_DESC> inputelements;
	DXVertexManager::BuildDefaultInputelementdesc(inputelements, VERTEXVERSION3);
	PSOInitData psoinitdata;
	psoinitdata.type = PSOType::GRAPHICS;

	DX12Shader* vs = new DX12Shader();
	DX12Shader* ps = new DX12Shader();
	vs->Init(L"shaders/lightingtest/LightingTestVertexShader.hlsl", DX12Shader::ShaderType::VS);
	ps->Init(L"shaders/lightingtest/LightingTestPixelShader.hlsl", DX12Shader::ShaderType::PS);
	psoinitdata.m_shaderstouse.push_back(vs); psoinitdata.m_shaderstouse.push_back(ps);
	DX12PSO::DefaultInitPSOData(psoinitdata);
	psoinitdata.psodesc.graphicspsodesc.PS.BytecodeLength = ps->GetCompiledCodeSize();
	psoinitdata.psodesc.graphicspsodesc.PS.pShaderBytecode = ps->GetCompiledCode();
	psoinitdata.psodesc.graphicspsodesc.VS.BytecodeLength = vs->GetCompiledCodeSize();
	psoinitdata.psodesc.graphicspsodesc.VS.pShaderBytecode = vs->GetCompiledCode();
	//root signature setup
	vector < D3D12_DESCRIPTOR_RANGE> descrangestouserootparam1;
	vector<D3D12_ROOT_PARAMETER> rootparams;
	{


		//input assembler setup

		psoinitdata.psodesc.graphicspsodesc.InputLayout.NumElements = (UINT)inputelements.size();
		psoinitdata.psodesc.graphicspsodesc.InputLayout.pInputElementDescs = inputelements.data();

		//psoinitdata.psodesc.graphicspsodesc.RasterizerState.FillMode = D3D12_FILL_MODE_WIREFRAME;
		{
			D3D12_ROOT_PARAMETER rootparam0 = BuildBasicCameraDataRootConstantParameterCommon();
			rootparams.push_back(rootparam0);
			//making mat table srv range
			D3D12_DESCRIPTOR_RANGE materialtablerange = {};
			materialtablerange.OffsetInDescriptorsFromTableStart = 0;
			materialtablerange.NumDescriptors = 1;
			materialtablerange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE::D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
			materialtablerange.RegisterSpace = 1;
			materialtablerange.BaseShaderRegister = 0;
			//local light srv data range
			D3D12_DESCRIPTOR_RANGE locallightdatarange = {};
			locallightdatarange.OffsetInDescriptorsFromTableStart = 0;
			locallightdatarange.NumDescriptors = 1;
			locallightdatarange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE::D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
			locallightdatarange.RegisterSpace = 0;
			locallightdatarange.BaseShaderRegister = 0;
			locallightdatarange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
			//instance data srv data range
			D3D12_DESCRIPTOR_RANGE instancedatarange = {};
			instancedatarange.OffsetInDescriptorsFromTableStart = 0;
			instancedatarange.NumDescriptors = 1;
			instancedatarange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE::D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
			instancedatarange.RegisterSpace = 1;
			instancedatarange.BaseShaderRegister = 1;
			instancedatarange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
			//making unbound range so make sure it is last range
			D3D12_DESCRIPTOR_RANGE texturesrvrange = {};
			texturesrvrange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE::D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
			texturesrvrange.BaseShaderRegister = 1;
			texturesrvrange.RegisterSpace = 0;
			texturesrvrange.NumDescriptors = -1;
			texturesrvrange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
			//order of range is important here else issue in unbound range(all texture).
			descrangestouserootparam1.push_back(materialtablerange);
			descrangestouserootparam1.push_back(locallightdatarange);
			descrangestouserootparam1.push_back(instancedatarange);
			descrangestouserootparam1.push_back(texturesrvrange);
			






			D3D12_ROOT_PARAMETER rootparam1 = {};
			rootparam1.ParameterType = D3D12_ROOT_PARAMETER_TYPE::D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
			rootparam1.DescriptorTable.NumDescriptorRanges = descrangestouserootparam1.size();
			rootparam1.DescriptorTable.pDescriptorRanges = descrangestouserootparam1.data();
			rootparam1.ShaderVisibility = D3D12_SHADER_VISIBILITY::D3D12_SHADER_VISIBILITY_ALL;
			rootparams.push_back(rootparam1);
			D3D12_ROOT_PARAMETER rootparam2 = {};
			rootparam2.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			rootparam2.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
			rootparam2.Constants.Num32BitValues = sizeof(Model::MaterialConstants) / 4;
			rootparam2.Constants.RegisterSpace = 1;
			rootparam2.Constants.ShaderRegister = 1;
			rootparams.push_back(rootparam2);
			D3D12_ROOT_PARAMETER rootparam3 = {};
			rootparam3.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			rootparam3.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
			rootparam3.Constants.Num32BitValues = sizeof(CustomMaterial) / 4;
			rootparam3.Constants.RegisterSpace = 0;
			rootparam3.Constants.ShaderRegister = 2;
			rootparams.push_back(rootparam3);
			D3D12_ROOT_PARAMETER rootparam4 = {};
			rootparam4.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			rootparam4.ShaderVisibility = D3D12_SHADER_VISIBILITY::D3D12_SHADER_VISIBILITY_ALL;
			rootparam4.Constants.Num32BitValues = sizeof(GeneralData) / 4;
			rootparam4.Constants.RegisterSpace = 0;
			rootparam4.Constants.ShaderRegister = 3;
			rootparams.push_back(rootparam4);


			vector<D3D12_STATIC_SAMPLER_DESC> staticsamplers;
			{
				D3D12_STATIC_SAMPLER_DESC simplesampler = {};
				simplesampler.Filter = D3D12_FILTER::D3D12_FILTER_MIN_MAG_MIP_LINEAR;
				simplesampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE::D3D12_TEXTURE_ADDRESS_MODE_WRAP;
				simplesampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE::D3D12_TEXTURE_ADDRESS_MODE_WRAP;
				simplesampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE::D3D12_TEXTURE_ADDRESS_MODE_WRAP;
				simplesampler.MipLODBias = 0;
				simplesampler.MaxAnisotropy = 0;
				simplesampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
				simplesampler.BorderColor = D3D12_STATIC_BORDER_COLOR::D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
				simplesampler.MinLOD = 0.0f;
				simplesampler.MaxLOD = D3D12_FLOAT32_MAX;
				simplesampler.ShaderRegister = 0;
				simplesampler.RegisterSpace = 0;
				simplesampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
				staticsamplers.push_back(simplesampler);
			}
			psoinitdata.rootsignature.BuidDesc(rootparams, staticsamplers);
		}
	}
	m_pso.Init(m_creationdevice, psoinitdata);
	{
		//for alpha blending version of pso set alpha blending properties to basic pso settings.
		//blendstate setup
		DX12PSO::SetPSOData_DefaultAlphaSettings(psoinitdata, DX12PSO::PSOBlendingSetting::STRAIGHT_ALPHA);
		//turn off z write for alphablending
		psoinitdata.psodesc.graphicspsodesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
		//we do not need to rehold the shaders here in blending pso so clear held shaders list(already passed and hence managed in non alpha blending version of pso and shaders used for both psos are same hence not required to pass the same list of shaders to be managed to alpha version of pso as well).
		psoinitdata.m_shaderstouse.clear();
		//pso for debug draw regarding lights' area
		m_pso_alphablending.Init(m_creationdevice, psoinitdata);
		{
			vector<D3D12_ROOT_PARAMETER> rootparams_lightDebug;
			D3D12_ROOT_PARAMETER rootparam0_lightDebug = BuildBasicCameraDataRootConstantParameterCommon();
			rootparams_lightDebug.push_back(rootparam0_lightDebug);
			D3D12_ROOT_PARAMETER rootparam1_lightDebug = {};
			rootparam1_lightDebug.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
			rootparam1_lightDebug.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
			rootparam1_lightDebug.Constants.Num32BitValues = sizeof(DebugRenderData) / 4;
			rootparam1_lightDebug.Constants.RegisterSpace = 0;
			rootparam1_lightDebug.Constants.ShaderRegister = 2;
			rootparams_lightDebug.push_back(rootparam1_lightDebug);

			PSOInitData psoinitdata_lightDebug;
			vector<D3D12_INPUT_ELEMENT_DESC> inputelements_debugdraw;
			//change this as debug draw wil use just positions
			DXVertexManager::BuildDefaultInputelementdesc(inputelements_debugdraw, VERTEXVERSION3);

			DX12Shader* vs_debugDraw = new DX12Shader();
			DX12Shader* ps_debugDraw = new DX12Shader();
			vs_debugDraw->Init(L"shaders/lightingtest/LightingTest_LightDebugVertexShader.hlsl", DX12Shader::ShaderType::VS);
			ps_debugDraw->Init(L"shaders/lightingtest/LightingTest_LightDebugPixelShader.hlsl", DX12Shader::ShaderType::PS);
			psoinitdata_lightDebug.m_shaderstouse.push_back(vs_debugDraw); psoinitdata_lightDebug.m_shaderstouse.push_back(ps_debugDraw);
			DX12PSO::DefaultInitPSOData_Graphics(psoinitdata_lightDebug);
			psoinitdata_lightDebug.psodesc.graphicspsodesc.PS.BytecodeLength = ps_debugDraw->GetCompiledCodeSize();
			psoinitdata_lightDebug.psodesc.graphicspsodesc.PS.pShaderBytecode = ps_debugDraw->GetCompiledCode();
			psoinitdata_lightDebug.psodesc.graphicspsodesc.VS.BytecodeLength = vs_debugDraw->GetCompiledCodeSize();
			psoinitdata_lightDebug.psodesc.graphicspsodesc.VS.pShaderBytecode = vs_debugDraw->GetCompiledCode();

			//input assembler setup

			psoinitdata_lightDebug.psodesc.graphicspsodesc.InputLayout.NumElements = (UINT)inputelements_debugdraw.size();
			psoinitdata_lightDebug.psodesc.graphicspsodesc.InputLayout.pInputElementDescs = inputelements_debugdraw.data();
			psoinitdata_lightDebug.rootsignature.BuidDesc(rootparams_lightDebug, vector<D3D12_STATIC_SAMPLER_DESC>());
			m_pso_LightDebugDraw.Init(m_creationdevice, psoinitdata_lightDebug);
			
		}
	}
}
void LightingTestApplication::IMGUIRenderAdditional()
{
	//imgui mouse lock related
	{
		ImGui::Text("press 'x' key to toggle mouse camera move lock");
		char currentMouseMoveState[30];
		snprintf(currentMouseMoveState, 30, "mouse move camera allowed:%d", m_Imgui_mousecontrol_camera);
		ImGui::Text(currentMouseMoveState);
	}
	ImGui::Text("light properties:-");
	ImGui::Checkbox("usedirectionallight only", &m_useDirectionalLighting);
	//test lighting source
	{

		ImGui::Text("test local light type:");
		{
			int tmplightType = 0;
			if (ImGui::RadioButton("point light", &tmplightType, static_cast<int>(LIGHTTYPE::POINTLIGHT)))
			{
				m_testLightType = LIGHTTYPE::POINTLIGHT;
			}
			if (ImGui::RadioButton("spot light", &tmplightType, static_cast<int>(LIGHTTYPE::POINTLIGHT)))
			{
				m_testLightType = LIGHTTYPE::SPOTLIGHT;
				}
		}
	}
	//pointlight related
	{
		XMFLOAT3 tmppLightPos{ m_pointLightprimary.lightPos.x,m_pointLightprimary.lightPos.y,m_pointLightprimary.lightPos.z };
		ImGui::InputFloat3("point light_position", (float*)(&tmppLightPos));
		m_pointLightprimary.lightPos.x = tmppLightPos.x;
		m_pointLightprimary.lightPos.y = tmppLightPos.y;
		m_pointLightprimary.lightPos.z = tmppLightPos.z;
	}
	//directional light related
	{
		ImGui::InputFloat3("directionallight_direction", (float*)(&m_generalOptions.lightDir));
	}
	//spotlight related
	{
		XMFLOAT3 tmppLightPos_spot{ m_spotLightprimary.lightPos.x,m_spotLightprimary.lightPos.y,m_spotLightprimary.lightPos.z };
		ImGui::InputFloat3("spot light_position", (float*)(&tmppLightPos_spot));
		m_spotLightprimary.lightPos.x = tmppLightPos_spot.x;
		m_spotLightprimary.lightPos.y = tmppLightPos_spot.y;
		m_spotLightprimary.lightPos.z = tmppLightPos_spot.z;
		//notice here we pass 4th value as coverage angle in degrees to control it which can be used to utilize coverage
		XMFLOAT4 tmppLightDir_spot{ m_spotLightprimary.lightDir.x,m_spotLightprimary.lightDir.y,m_spotLightprimary.lightDir.z,m_spotLightprimary.coverageAngle };
		ImGui::InputFloat4("spot light_dir", (float*)(&tmppLightDir_spot));
		m_spotLightprimary.lightDir.x = tmppLightDir_spot.x;
		m_spotLightprimary.lightDir.y = tmppLightDir_spot.y;
		m_spotLightprimary.lightDir.z = tmppLightDir_spot.z;
		m_spotLightprimary.coverageAngle = tmppLightDir_spot.w;
		m_spotLightprimary.lightDir.w = cos(XMConvertToRadians(m_spotLightprimary.coverageAngle));
	}
	//IMGUISimpleTestRender();
}
void LightingTestApplication::ProcessWindowProcEvent(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{

	m_maincameracontroller.ProcessWindowProcEvent(hwnd, uMsg, wParam, lParam);
	if (uMsg == WM_CHAR)
	{
		char charpressed = (char)wParam;
		if (charpressed == 'x')
		{
			m_Imgui_mousecontrol_camera = !m_Imgui_mousecontrol_camera;
			m_maincameracontroller.AllowMouseMovementProcessing(m_Imgui_mousecontrol_camera);
		}
	}

}
void LightingTestApplication::UpdateLocalLightBufferData()
{
	if (m_localLightdatabufferNeedUpdate)
	{
		BufferMapParams lightBufferwriteparams = {};
		lightBufferwriteparams.range.Begin = 0;
		lightBufferwriteparams.range.End = m_localLightsBuffer.GetSize();
		void* lightbuffmapped = m_localLightsBuffer.Map(lightBufferwriteparams);
		memcpy(lightbuffmapped, m_localLights.data(), m_localLightsBuffer.GetSize());
		m_localLightsBuffer.UnMap(lightBufferwriteparams);
		m_localLightdatabufferNeedUpdate = false;
	}
}
void LightingTestApplication::UpdateInstanceDataBuffer()
{
	BufferMapParams instanceBufferwriteparams = {};
	instanceBufferwriteparams.range.Begin = 0;
	instanceBufferwriteparams.range.End = m_testCubeInstanceDataBuffer.GetSize();
	void* instanceDatabuffmapped = m_testCubeInstanceDataBuffer.Map(instanceBufferwriteparams);
	memcpy(instanceDatabuffmapped, m_instanceData.data(), m_testCubeInstanceDataBuffer.GetSize());
	m_testCubeInstanceDataBuffer.UnMap(instanceBufferwriteparams);
}
D3D12_ROOT_PARAMETER LightingTestApplication::BuildBasicCameraDataRootConstantParameterCommon()
{
	
	D3D12_ROOT_PARAMETER rootParamCamConst = {};
	const bool initAsdescriptor = true;
	//init as 32 bit const
	if (!initAsdescriptor)
	{
		rootParamCamConst.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
		rootParamCamConst.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
		rootParamCamConst.Constants.Num32BitValues = sizeof(ShaderTransformConstants_GeneralComplete) / 4;
		rootParamCamConst.Constants.RegisterSpace = 0;
		rootParamCamConst.Constants.ShaderRegister = 0;
	}
	//init as cbv
	else
	{
		rootParamCamConst.ParameterType = D3D12_ROOT_PARAMETER_TYPE::D3D12_ROOT_PARAMETER_TYPE_CBV;
		rootParamCamConst.Descriptor.ShaderRegister = 0;
		rootParamCamConst.Descriptor.RegisterSpace = 0;
	}

	return rootParamCamConst;
}
void LightingTestApplication::UpdateCamConstBufferForModel(Model& aModel,const CameraMatriciesData& camMatData, DX12Buffer& camConstBuffer)
{
	ShaderTransformConstants_GeneralComplete camConstData = {};
	 camConstData.model = aModel.GetTransform();
	 camConstData.view = camMatData.viewMat;
	 camConstData.projection = camMatData.projectionMat;
	 camConstData.mvp = XMMatrixMultiply(camConstData.model, camMatData.vpMat);
	 //update data in buffer
	 BufferMapParams camConstwriteparams = {};
	 camConstwriteparams.range.Begin = 0;
	 camConstwriteparams.range.End = camConstBuffer.GetSize();
	 void* camConstBuffMapped = camConstBuffer.Map(camConstwriteparams);
	 memcpy(camConstBuffMapped, &camConstData, camConstBuffer.GetSize());
	 camConstBuffer.UnMap(camConstwriteparams);
	 
}

void LightingTestApplication::UpdateCamConstBufferCommonModelMat(const CameraMatriciesData& camMatData, DX12Buffer& camConstBuffer, XMMATRIX modelMatrix)
{
	ShaderTransformConstants_GeneralComplete camConstData = {};
	camConstData.model = modelMatrix;
	camConstData.view = camMatData.viewMat;
	camConstData.projection = camMatData.projectionMat;
	camConstData.mvp = XMMatrixMultiply(camConstData.model, camMatData.vpMat);
	//update data in buffer
	BufferMapParams camConstwriteparams = {};
	camConstwriteparams.range.Begin = 0;
	camConstwriteparams.range.End = camConstBuffer.GetSize();
	void* camConstBuffMapped = camConstBuffer.Map(camConstwriteparams);
	memcpy(camConstBuffMapped, &camConstData, camConstBuffer.GetSize());
	camConstBuffer.UnMap(camConstwriteparams);

}

LightingTestApplication::LocalLightData LightingTestApplication::GetLocalLightDataFromPointLight(const PointLight& pointlight)
{
	LocalLightData locallightdata = {};
	locallightdata.lightPos = pointlight.lightPos;
	locallightdata.lightPos.w = static_cast<float>(LIGHTTYPE::POINTLIGHT);
	locallightdata.lightCol = pointlight.lightCol;
	locallightdata.lightExtras = pointlight.lightAttenuation;
	return locallightdata;
}
LightingTestApplication::LocalLightData LightingTestApplication::GetLocalLightDataFromSpotLight(const SpotLight& spotlight)
{
	LocalLightData locallightdata = {};
	locallightdata.lightPos = spotlight.lightPos;
	locallightdata.lightPos.w = static_cast<float>(LIGHTTYPE::SPOTLIGHT);
	locallightdata.lightCol = spotlight.lightCol;
	locallightdata.lightExtras = spotlight.lightDir;
	return locallightdata;
}
int LightingTestApplication::GetLightIndexLocalLightBuffer(LIGHTTYPE lighttype)
{
	switch (lighttype)
	{
	case LightingTestApplication::LIGHTTYPE::POINTLIGHT:
		return 0;
	case LightingTestApplication::LIGHTTYPE::SPOTLIGHT:
		return 1;
	default:
		break;
	}
	return -1;
}
void LightingTestApplication::GetLightAreaRepresentationVerticies(const SpotLight& spotLight, VertexVersion vertVersion, vector<VertexBase*>& outverticies)
{
	const XMFLOAT3 pointColour = { 0.0f,1.0f,0.0f };
	//others are not supported right now
	assert(vertVersion == VertexVersion::VERTEXVERSION3);
	
	//light position point
	VertexBase* lightPosPoint = nullptr;
	//light direction end point
	VertexBase* lightDirEndPoint = nullptr;
	//light direction end point(need to draw triangle because pso has topology triamngle simply repeat the first point)
	VertexBase* lightDirEndPoint_triEnd = nullptr;

	switch (vertVersion)
	{
	case VERTEXVERSION3:
		//----------start point----------
	{
		VertexV3* lightPosPointV3 = new VertexV3();
		lightPosPointV3->m_position.x = spotLight.lightPos.x;
		lightPosPointV3->m_position.y = spotLight.lightPos.y;
		lightPosPointV3->m_position.z = spotLight.lightPos.z;
		//passing colour here in normal as no point of normal in a representation point
		lightPosPointV3->m_normal = pointColour;
		//pass 0 for uv as not used in representation.
		lightPosPointV3->m_uv = { 0.0f,0.0f };
		lightPosPoint = lightPosPointV3;
	}
		//----------dir end point----------
	{
		VertexV3* lightDirEndPointV3 = new VertexV3();

		lightDirEndPointV3->m_position.x = spotLight.lightPos.x;
		lightDirEndPointV3->m_position.y = spotLight.lightPos.y;
		lightDirEndPointV3->m_position.z = spotLight.lightPos.z;
		XMFLOAT3 spotLightDirF3 = { spotLight.lightDir.x,spotLight.lightDir.y,spotLight.lightDir.z };
		spotLightDirF3 = DXMathUtil::NormalizeFloat3(spotLightDirF3);
		lightDirEndPointV3->m_position = DXMathUtil::AddFloat3(lightDirEndPointV3->m_position, spotLightDirF3);
		//passing colour here in normal as no point of normal in a representation point
		lightDirEndPointV3->m_normal = pointColour;
		//pass 0 for uv as not used in representation.
		lightDirEndPointV3->m_uv = { 0.0f,0.0f };
		lightDirEndPoint = lightDirEndPointV3;
	}
	//----------dir end point tri end----------
	{
		//repeat start point to complete triangle
		VertexV3* lightPosPointV3 = new VertexV3();
		lightPosPointV3->m_position.x = spotLight.lightPos.x;
		lightPosPointV3->m_position.y = spotLight.lightPos.y;
		lightPosPointV3->m_position.z = spotLight.lightPos.z;
		//passing colour here in normal as no point of normal in a representation point
		lightPosPointV3->m_normal = pointColour;
		//pass 0 for uv as not used in representation.
		lightPosPointV3->m_uv = { 0.0f,0.0f };
		lightDirEndPoint_triEnd = lightPosPointV3;
	}
		break;
	}
	outverticies.push_back(lightPosPoint);
	outverticies.push_back(lightDirEndPoint);
	outverticies.push_back(lightDirEndPoint_triEnd);

}
void LightingTestApplication::BuildLightAreaRepresentationModel(const SpotLight& spotLight, Model& outModel)
{
	{
		vector<VertexBase*> verticies;
		GetLightAreaRepresentationVerticies(spotLight, VertexVersion::VERTEXVERSION3, verticies);
		//set vertex buffer to model and init
		outModel = Model(ModelDataUploadMode::NOCOPY);
		outModel.SetVertexVersionUsed(VertexVersion::VERTEXVERSION3);
		outModel.InitVertexBuffer(m_creationdevice, verticies);
		outModel.UploadModelDatatoBuffers();
		
	}

}

LightingTestApplication::CustomMaterial LightingTestApplication::GetCustomMaterialDataDefault()
{
	CustomMaterial customMaterialData = {};
	customMaterialData.ambient = { 1.0f,1.0f,1.0f,1.0f };
	customMaterialData.usecustomMaterial = 1.0f;
	customMaterialData.lightingMode = static_cast<unsigned int>(LIGHTINGMODE::COMPLETELIGHTING_BASIC);
	customMaterialData.useMaterialTextures = 0.0f;
	customMaterialData.diffuse = XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);
	customMaterialData.specular = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
	customMaterialData.specularValue = 32.0f;
	DirectX::XMStoreFloat4(&customMaterialData.viewPos, m_maincamera.GetCamPos());
	return customMaterialData;
}

void LightingTestApplication::UpdateGeneralOptionsCommon(GeneralData& generalOptions)
{
	generalOptions.useInstanceData = 1.0f;
	generalOptions.instanceDataidx = 0.0f;
	generalOptions.usedirectionallight = m_useDirectionalLighting;
	generalOptions.testlightType = static_cast<float>(m_testLightType);
}