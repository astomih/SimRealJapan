#include "DWBuilder.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionParticleRelativeTime.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEmitterFactoryNew.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraScriptSource.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeOutput.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"

namespace DWAssets
{
static UMaterial* SpriteMaterial(bool Snow)
{
    FString Leaf = Snow ? TEXT("Materials/M_DWSnow") : TEXT("Materials/M_DWRain");
    if (Exists(Leaf)) return LoadObject<UMaterial>(nullptr,*Name(Leaf));
    FGraph G{Create<UMaterial>(Leaf)};
    G.Mat->BlendMode=BLEND_Translucent;
    G.Mat->bUsedWithNiagaraSprites=true;
    G.Mat->SetShadingModel(MSM_DefaultLit);
    G.Mat->TranslucencyLightingMode=TLM_VolumetricNonDirectional;
    auto* Out=G.Mat->GetEditorOnlyData();
    auto* Color=G.Node<UMaterialExpressionConstant3Vector>(-330,-250);
    Color->Constant=FLinearColor(.84,.92,1);
    Out->BaseColor.Connect(0,Color);
    auto* Mask=G.Code(Snow ?
        TEXT("return OpenSky*Style.x*(1-smoothstep(.1,Style.y,length(UV-.5)))*saturate(min(Age,1-Age)*10);") :
        TEXT("return OpenSky*Style.x*(1-smoothstep(.01,Style.y,abs(UV.x-.5)))*(1-smoothstep(.035,Style.z,abs(UV.y-.5)))*saturate(min(Age,1-Age)*10);"),-330,80);
    G.Bind(Mask,TEXT("UV"),G.Node<UMaterialExpressionTextureCoordinate>(-750,50));
    G.Bind(Mask,TEXT("Age"),G.Node<UMaterialExpression>(-750,250,LoadClass<UMaterialExpression>(nullptr,TEXT("/Script/Engine.MaterialExpressionParticleRelativeTime"))));
    G.Bind(Mask,TEXT("Style"),G.Vector(TEXT("DropStyle"),Snow ? FLinearColor(.97,.49,.5,0) : FLinearColor(.45,.055,.5,0),-480));
    G.Bind(Mask,TEXT("OpenSky"),G.Shelter(G.Node<UMaterialExpressionWorldPosition>(-1780,500)));
    Out->Opacity.Connect(0,Mask);
    return G.Finish() ? G.Mat : nullptr;
}

static bool BuildParticles(bool Snow)
{
    const FString Leaf = Snow ? TEXT("Niagara/NS_DWSnow") : TEXT("Niagara/NS_DWRain");
    if (Exists(Leaf)) return true;
    UMaterial* Material=SpriteMaterial(Snow);
    if (!Material) return false;
    UNiagaraSystem* System=Create<UNiagaraSystem>(Leaf);
    UNiagaraSystemFactoryNew::InitializeSystem(System,true);
    auto* Emitter=NewObject<UNiagaraEmitter>(GetTransientPackage());
    UNiagaraEmitterFactoryNew::InitializeEmitter(Emitter,true);
    auto* Data=Emitter->GetLatestEmitterData();
    Data->SimTarget=ENiagaraSimTarget::GPUComputeSim;
    Data->bLocalSpace=false;
    Data->CalculateBoundsMode=ENiagaraEmitterCalculateBoundMode::Fixed;
    Data->FixedBounds=FBox(FVector(-15000),FVector(15000));
    auto* Renderer=CastChecked<UNiagaraSpriteRendererProperties>(Data->GetRenderers()[0]);
    Renderer->Material=Material;
    auto& MaterialVar=Renderer->MaterialUserParamBinding.Parameter;
    MaterialVar.SetName(TEXT("User.WeatherMaterial"));
    System->GetExposedParameters().AddParameter(MaterialVar);
    System->GetExposedParameters().SetUObject(Material,MaterialVar);
    Renderer->Alignment=Snow ? ENiagaraSpriteAlignment::Unaligned : ENiagaraSpriteAlignment::VelocityAligned;

    auto* Graph=CastChecked<UNiagaraScriptSource>(Data->GraphSource)->NodeGraph.Get();
    auto* Spawn=Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleSpawnScript);
    auto* Update=Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleUpdateScript);
    if (!Spawn || !Update) return false;
    auto Add=[](UNiagaraNodeOutput* Output, const TCHAR* Path,int32 Index)
    {
        auto* Script=LoadObject<UNiagaraScript>(nullptr,Path);
        return Script ? FNiagaraStackGraphUtilities::AddScriptModuleToStack(Script,*Output,Index) : nullptr;
    };
    auto* Box=Add(Spawn,TEXT("/Niagara/Modules/Spawn/Location/BoxLocation.BoxLocation"),1);
    if (!Box) return false;
    UNiagaraNodeFunctionCall* Rate=nullptr;
    UNiagaraNodeFunctionCall* Velocity=nullptr;
    for (UEdGraphNode* Node:Graph->Nodes)
    {
        if (auto* Call=Cast<UNiagaraNodeFunctionCall>(Node))
        {
            if (Call->GetFunctionName().StartsWith(TEXT("SpawnRate"))) Rate=Call;
            if (Call->GetFunctionName().StartsWith(TEXT("AddVelocity"))) Velocity=Call;
        }
    }
    if (!Rate || !Velocity) return false;
    auto Link=[System](UNiagaraNodeFunctionCall* Node,FName Key,FName NameIn,FNiagaraTypeDefinition Type,auto Value)
    {
        FNiagaraVariable Var(Type,NameIn);
        System->GetExposedParameters().SetParameterValue(Value,Var,true);
        auto Alias=FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(FNiagaraParameterHandle::CreateModuleParameterHandle(Key),Node);
        auto& Pin=FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(*Node,Alias,Type,FGuid(),FGuid());
        FNiagaraStackGraphUtilities::SetLinkedValueHandleForFunctionInput(Pin,FNiagaraParameterHandle(NameIn),{Var});
    };
    Link(Rate,TEXT("SpawnRate"),TEXT("User.Rate"),FNiagaraTypeDefinition::GetFloatDef(),800.f);
    Link(Velocity,TEXT("Velocity"),TEXT("User.Motion"),FNiagaraTypeDefinition::GetVec3Def(),FVector3f(0,0,-850));
    Link(Box,TEXT("Box Size"),TEXT("User.Region"),FNiagaraTypeDefinition::GetVec3Def(),FVector3f(2400,2400,600));
    TArray<FNiagaraVariable> Vars={FNiagaraVariable(FNiagaraTypeDefinition::GetVec2Def(),TEXT("Particles.SpriteSize")),
                                  FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(),TEXT("Particles.Lifetime"))};
    TArray<FString> Values={Snow ? TEXT("(X=2.6,Y=2.6)") : TEXT("(X=10,Y=32)"), Snow ? TEXT("3.5") : TEXT("1.35")};
    FNiagaraStackGraphUtilities::AddParameterModuleToStack(Vars,*Spawn,INDEX_NONE,Values);
    if (Snow)
    {
        Add(Update,TEXT("/Niagara/Modules/Update/Forces/CurlNoiseForce.CurlNoiseForce"),2);
        Add(Update,TEXT("/Niagara/Modules/Update/Forces/Drag.Drag"),3);
    }
    if (!Add(Update,TEXT("/Niagara/Modules/Collision/Collision.Collision"),INDEX_NONE)) return false;
    FNiagaraEditorUtilities::AddEmitterToSystem(*System,*Emitter,Emitter->GetExposedVersion().VersionGuid,true);
    System->RequestCompile(true);
    System->WaitForCompilationComplete(false,false);
    return System->IsValid() && Save(System);
}
bool BuildPrecipitation() { return BuildParticles(false) && BuildParticles(true); }
}
