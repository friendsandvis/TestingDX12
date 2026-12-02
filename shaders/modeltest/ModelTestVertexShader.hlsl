struct VSIn
{
    float3 vpos:POS;
	float3 normal:NORMAL;
	float2 vuv:VUV;
};

struct VSConstants
{
//matrix is alias for float4x4
	matrix mvp;
	matrix model;
	matrix view;
	matrix projection;
};
struct EssentialTransformConstant
{
	uint transformConstIdx;
};
StructuredBuffer<VSConstants> vertexconsts:register(t1, space1);
ConstantBuffer<EssentialTransformConstant> transformconsts:register(b2,space0);
struct VSOut
{
    float4 pos : SV_Position;
	float3 normal: NORM;
	float4 pixelpos : PIXPOS;
	float2 uv:UV;
};

VSOut main(VSIn input)
{
    VSOut output;

		
		VSConstants transformConsts_touse = vertexconsts[transformconsts.transformConstIdx];
		output.pos =mul(transformConsts_touse.mvp,float4(input.vpos,1.0f));
		output.normal=normalize(input.normal);
		output.pixelpos = mul(transformConsts_touse.model,float4(input.vpos,1.0f));
		output.uv=input.vuv;

    return output;
}