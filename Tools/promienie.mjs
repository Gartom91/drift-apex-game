// Tworzy Shaders/Gen/Promienie.usf: wariant shadera śledzenia ścieżek z zainstalowanego silnika z oszczędniejszym światłem odbitym.
// Kodu silnika nie wolno umieszczać w repozytorium, dlatego plik powstaje na miejscu: node Tools/promienie.mjs "<folder UE_5.8>"
import fs from 'node:fs'; import path from 'node:path';
const ue = process.argv[2], out = path.join(import.meta.dirname, '..', 'Shaders', 'Gen'), dir = '/Engine/Private/PathTracing/';
let s = fs.readFileSync(path.join(ue, 'Engine/Shaders/Private/PathTracing/PathTracingDebug.usf'), 'utf8').replace(/\r/g, '');
const put = (a, b, n = 1) => { const c = s.split(a).length - 1; if (c !== n) throw new Error(`Silnik ma inny shader: „${a.slice(0, 70)}” jest ${c} razy zamiast ${n}`); s = s.split(a).join(b); };
s = s.replace(/#include "((?!\/)[^"]+)"/g, (_, f) => `#include "${path.posix.normalize(dir + f)}"`);
// Rozproszony promień dalej niż FAR metrów prawie nic nie wnosi, a niebo jest liczone osobno
put('	PathState.Ray.TMax = RAY_DEFAULT_T_MAX;\n	ApplyRayBias(', '	PathState.Ray.TMax = MaterialSample.Roughness > .35 ? DAX_FAR : RAY_DEFAULT_T_MAX;\n	ApplyRayBias(');
// Odbite światło liczy się w części pikseli, a wynik jest odpowiednio mocniejszy, więc średnia zostaje ta sama
put('	if (ContinuationProb < 1)\n', '	if (Bounce == 0 && MaterialSample.Roughness > .35) ContinuationProb *= DAX_KEEP(PackedPayload.HitT);\n	if (ContinuationProb < 1)\n');
// W odbitym świetle połysku i tak nie widać, więc powierzchnia trafiona dalszym promieniem świeci jak matowa. Pełny model zostaje dla tego, co widzi kamera
put('#include "/Engine/Private/PathTracing/PathTracingCommon.ush"\n', '#include "/Engine/Private/PathTracing/PathTracingCommon.ush"\n#include "/DriftApex/Rays.ush"\n');
put('#define EVALUATE_MATERIAL_BSDF      1 ', '#define EVALUATE_MATERIAL_BSDF      (PATH_TRACER_KERNEL_TYPE == PATH_TRACER_KERNEL_CAMERA) ');
put('Payload.BSDFOpacity * Payload.DiffuseColor, SampledValue.w', 'Payload.BSDFOpacity * (Payload.DiffuseColor + Payload.SpecularColor), SampledValue.w');
put('CreateMaterialEval(Payload.DiffuseColor * LightDiffuseSpecularScale.x', 'CreateMaterialEval((Payload.DiffuseColor + Payload.SpecularColor) * LightDiffuseSpecularScale.x', 2);
// W nocy silnik robi jeszcze jedno odbicie, żeby trafić w świecące szyldy. Zostaje dla luster (mokra jezdnia, szyby), a w świetle rozproszonym i tak go nie widać
put('	if (bLastBounce || (Bounce + 1 == MaxBounces && EnableEmissive == 0))\n', '	if (bLastBounce || (Bounce + 1 == MaxBounces && EnableEmissive == 0) || (Bounce > 0 && DAX_ENDS(PathState.GetPathRoughness())))\n');
// Szyby i woda nie świecą rozproszonym światłem, więc promień światła odbitego nie szuka ich osobno
put('        const uint InstanceInclusionMaskTranslucent = PathState.GetInstanceInclusionMaskTranslucent();\n', '        const uint InstanceInclusionMaskTranslucent = DAX_THIN(PathState.GetPathRoughness()) ? 0 : PathState.GetInstanceInclusionMaskTranslucent();\n');
// Wycięcia w liściach sprawdza się tylko tam, gdzie widzi je kamera: w cieniu i w świetle odbitym od dalszych powierzchni liść jest pełny
put('	const uint RayFlags = GetPathTracingHairRayFlags(PathState.Ray.Origin);\n', '	const uint RayFlags = GetPathTracingHairRayFlags(PathState.Ray.Origin) | (DAX_FULL(PathState.GetPathRoughness()) ? RAY_FLAG_FORCE_OPAQUE : 0);\n');
put('RAY_FLAG_SKIP_CLOSEST_HIT_SHADER | GetPathTracingHairRayFlags(Ray.Origin);', 'RAY_FLAG_SKIP_CLOSEST_HIT_SHADER | GetPathTracingHairRayFlags(Ray.Origin) | (DAX_FULL(PreviousPathRoughness) ? RAY_FLAG_FORCE_OPAQUE : 0);');
// Promienie widzą uproszczone drzewa, a liść tuż przed kamerą wygląda wtedy jak ostry odłamek. Promień z kamery przechodzi przez liście bliższe niż DAX_LEAF; gałęzie i pnie zostają
put(`		PathState.Ray.GetNativeDesc(),
		OpaquePackedPayload);
#endif
`, `		PathState.Ray.GetNativeDesc(),
		OpaquePackedPayload);
#endif
#if PATH_TRACER_KERNEL_TYPE == PATH_TRACER_KERNEL_CAMERA
	for (int DaxN = 0; DaxN < 6 && OpaquePackedPayload.IsHit() && OpaquePackedPayload.HitT < DAX_LEAF && OpaquePackedPayload.GetPathTracingShadingModelID() == PATH_TRACING_SHADINGMODELID_FOLIAGE; DaxN++)
	{
		PathState.Ray.TMin = DaxN == 5 ? DAX_LEAF : OpaquePackedPayload.HitT * 1.0001 + .05;
		OpaquePackedPayload = InitPathTracingPayload(PathState.GetFirstScatterType(), PathState.GetPathRoughness()); OpaquePackedPayload.SetDBufferA(float4(0, 0, 0, 1)); OpaquePackedPayload.SetDBufferB(float4(0, 0, 0, 1)); OpaquePackedPayload.SetDBufferC(float4(0, 0, 0, 1)); OpaquePackedPayload.SetStochasticSlabRand(RandSample.y); OpaquePackedPayload.SetFlag(PATH_TRACING_PAYLOAD_INPUT_FLAG_IGNORE_TRANSLUCENT);
		TraceRay(TLAS, RayFlags, InstanceInclusionMaskOpaque, RAY_TRACING_SHADER_SLOT_MATERIAL, RAY_TRACING_NUM_SHADER_SLOTS, MissShaderIndex, PathState.Ray.GetNativeDesc(), OpaquePackedPayload);
	}
#endif
`);
if (process.argv[3] === 'proba') { // rozkłada koszt drugiego odbicia: 3 samo szukanie trafienia, 4 trafienie z materiałem, 5 bez cienia, 8 bez cienia od tego, co widzi kamera
	put('	const uint RayFlags = GetPathTracingHairRayFlags(PathState.Ray.Origin) | (DAX_FULL(PathState.GetPathRoughness())', '	const uint RayFlags = GetPathTracingHairRayFlags(PathState.Ray.Origin) | (View.GeneralPurposeTweak == 3 ? RAY_FLAG_SKIP_CLOSEST_HIT_SHADER : 0) | (DAX_FULL(PathState.GetPathRoughness())');
	put('	const bool bLastBounce = Bounce == MaxBounces;\n', '	const bool bLastBounce = Bounce == MaxBounces; if (Bounce > 0 && View.GeneralPurposeTweak == 4) { PathState.AccumulateRadiance(PathState.PathThroughput * PackedPayload.UnpackRadiance() * .001 + PackedPayload.HitT * 1e-9); return false; }\n');
	put('	const uint RayFlags = RAY_FLAG_CULL_BACK_FACING_TRIANGLES |', '	const uint RayFlags = (View.GeneralPurposeTweak == 10 ? RAY_FLAG_FORCE_OPAQUE : 0) | (View.GeneralPurposeTweak == 11 ? RAY_FLAG_SKIP_CLOSEST_HIT_SHADER : 0) | RAY_FLAG_CULL_BACK_FACING_TRIANGLES |');
	put('	const float3 TranslatedWorldPos = PathState.Ray.Origin + PackedPayload.HitT * PathState.Ray.Direction;\n	const float3 WorldNormal', '	if (View.GeneralPurposeTweak == 14) return false;\n	const float3 TranslatedWorldPos = PathState.Ray.Origin + PackedPayload.HitT * PathState.Ray.Direction;\n	const float3 WorldNormal');
	put('#if LIGHT_LOOP_METHOD == 0\n\n    #if LIGHT_SELECTION_METHOD', '	if (View.GeneralPurposeTweak == 16) { PathState.Radiance += MaterialSample.Weight * .1 * MaterialSample.Direction.z; return false; }\n#if LIGHT_LOOP_METHOD == 0\n\n    #if LIGHT_SELECTION_METHOD');
	put('	// sample new direction\n', '	if (View.GeneralPurposeTweak == 18) return false;\n	// sample new direction\n');
	put('	const float3 WorldNormal = PackedPayload.UnpackWorldNormal();\n	const uint', '	const float3 WorldNormal = PackedPayload.UnpackWorldNormal(); if (View.GeneralPurposeTweak == 19 && Bounce == 0 && WorldNormal.z < 2) { PathState.Radiance += WorldNormal * .1; return false; }\n	const uint');
	put('    if (TraceSample.HasSample())\n', '    if (TraceSample.HasSample() && (Bounce == 0 || View.GeneralPurposeTweak != 5) && (Bounce > 0 || View.GeneralPurposeTweak != 8))\n');
}
fs.mkdirSync(out, { recursive: true }); fs.writeFileSync(path.join(out, 'Promienie.usf'), '// Tworzy Tools/promienie.mjs, nie poprawiać ręcznie.\n' + s); console.log('Promienie.usf', s.length);
