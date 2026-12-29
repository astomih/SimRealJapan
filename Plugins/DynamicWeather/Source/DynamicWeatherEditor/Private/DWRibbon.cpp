#include "DWBuilder.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEmitterFactoryNew.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraScriptSource.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeAssignment.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraDataInterfaceArrayFloat.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"

namespace DWAssets
{
namespace Stack=FNiagaraStackGraphUtilities;
static UMaterial* RibbonMaterial()
{
    const FString Leaf=TEXT("Materials/M_DWLightning");
    if (Exists(Leaf)) return LoadObject<UMaterial>(nullptr,*Name(Leaf));
    FGraph G{Create<UMaterial>(Leaf)};
    G.Mat->bUsedWithNiagaraRibbons=true;
    G.Mat->TwoSided=true;
    G.Mat->BlendMode=BLEND_Additive;
    G.Mat->SetShadingModel(MSM_Unlit);
    auto* Color=G.Node<UMaterialExpressionConstant3Vector>(-350,-200);
    Color->Constant=FLinearColor(175000,200000,310000);
    auto* Mask=G.Code(TEXT("float d=abs(UV.y-.5); return exp(-14*d)+.08*exp(-5*d);"),-360,160);
    G.Bind(Mask,TEXT("UV"),G.Node<UMaterialExpressionTextureCoordinate>(-740,210));
    G.Mat->GetEditorOnlyData()->EmissiveColor.Connect(0,Color);
    G.Mat->GetEditorOnlyData()->Opacity.Connect(0,Mask);
    return G.Finish() ? G.Mat : nullptr;
}

static UEdGraphPin& Override(UNiagaraNodeFunctionCall* Node,FName Key,FNiagaraTypeDefinition Type)
{
    const auto Alias=FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(
        FNiagaraParameterHandle::CreateModuleParameterHandle(Key),Node);
    return Stack::GetOrCreateStackFunctionInputOverridePin(*Node,Alias,Type,FGuid(),FGuid());
}

static UNiagaraNodeFunctionCall* Dynamic(UEdGraphPin& Pin,const TCHAR* Path)
{
    auto* Script=LoadObject<UNiagaraScript>(nullptr,Path);
    UNiagaraNodeFunctionCall* Result=nullptr;
    if (Script) Stack::SetDynamicInputForFunctionInput(Pin,Script,Result);
    return Result;
}

bool BuildRibbon()
{
    const FString Leaf=TEXT("Niagara/NS_DWLightning");
    if (Exists(Leaf)) return true;
    auto* Material=RibbonMaterial();
    if (!Material) return false;
    auto* System=Create<UNiagaraSystem>(Leaf);
    UNiagaraSystemFactoryNew::InitializeSystem(System,true);
    auto* Emitter=NewObject<UNiagaraEmitter>(GetTransientPackage());
    UNiagaraEmitterFactoryNew::InitializeEmitter(Emitter,true);
    auto* Data=Emitter->GetLatestEmitterData();
    Data->bLocalSpace=false;
    Data->SimTarget=ENiagaraSimTarget::CPUSim;
    const FGuid Version=Emitter->GetExposedVersion().VersionGuid;
    Emitter->RemoveRenderer(Data->GetRenderers()[0],Version);
    auto* Ribbon=NewObject<UNiagaraRibbonRendererProperties>(Emitter);
    Ribbon->Material=Material;
    Ribbon->TessellationMode=ENiagaraRibbonTessellationMode::Disabled;
    Emitter->AddRenderer(Ribbon,Version);
    auto* Graph=CastChecked<UNiagaraScriptSource>(Data->GraphSource)->NodeGraph.Get();
    auto* Output=Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::EmitterUpdateScript);
    auto* Spawn=Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleSpawnScript);
    auto* Script=LoadObject<UNiagaraScript>(nullptr,TEXT("/Niagara/Modules/Emitter/SpawnBurst_Instantaneous.SpawnBurst_Instantaneous"));
    if (!Spawn || !Output || !Script) return false;
    for (UEdGraphNode* Node : Graph->Nodes)
    {
        if (auto* Call=Cast<UNiagaraNodeFunctionCall>(Node))
        {
            const auto NameIn=Call->GetFunctionName();
            if (NameIn.StartsWith(TEXT("SpawnRate")) || NameIn.StartsWith(TEXT("AddVelocity")))
                Stack::SetModuleIsEnabled(*Call,false);
        }
    }
    auto* Burst=Stack::AddScriptModuleToStack(Script,*Output);
    const auto Int=FNiagaraTypeDefinition::GetIntDef();
    const auto Float=FNiagaraTypeDefinition::GetFloatDef();
    const auto Position=FNiagaraTypeDefinition::GetPositionDef();
    FNiagaraVariable Count(Int,TEXT("User.PointCount"));
    FNiagaraVariable Width(Float,TEXT("User.Width"));
    FNiagaraVariable Points(FNiagaraTypeDefinition(UNiagaraDataInterfaceArrayPosition::StaticClass()),TEXT("User.Points"));
    auto& Store=System->GetExposedParameters();
    Store.SetParameterValue(0,Count,true);
    Store.SetParameterValue(100.f,Width,true);
    Store.AddParameter(Points);
    auto Link=[](UNiagaraNodeFunctionCall* Node,FName Key,const FNiagaraVariable& Variable)
    {
        auto& Pin=Override(Node,Key,Variable.GetType());
        Stack::SetLinkedValueHandleForFunctionInput(Pin,FNiagaraParameterHandle(Variable.GetName()),{Variable});
    };
    Link(Burst,TEXT("Spawn Count"),Count);
    const TArray<FNiagaraVariable> Targets={FNiagaraVariable(Position,TEXT("Particles.Position")),
        FNiagaraVariable(Float,TEXT("Particles.RibbonWidth")),FNiagaraVariable(Int,TEXT("Particles.RibbonLinkOrder")),
        FNiagaraVariable(Float,TEXT("Particles.Lifetime"))};
    auto* Assign=Stack::AddParameterModuleToStack(Targets,*Spawn,INDEX_NONE,
        {TEXT("(X=0,Y=0,Z=0)"),TEXT("100"),TEXT("0"),TEXT("0.82")});
    auto* Array=Dynamic(Override(Assign,TEXT("Particles.Position"),Position),
        TEXT("/Niagara/DynamicInputs/Arrays/SelectPositionFromArray.SelectPositionFromArray"));
    if (!Array) return false;
    bool Direct=false;
    for (auto* Pin:Array->Pins)
    {
        if (auto* Enum=Cast<UEnum>(Pin->PinType.PinSubCategoryObject.Get()); Enum && Enum->GetName()==TEXT("ENiagaraArraySamplingMode"))
        {
            Pin->DefaultValue=Enum->GetNameStringByIndex(1);
            Direct=true;
        }
    }
    if (!Direct) { UE_LOG(LogTemp,Error,TEXT("DW: missing array sampling switch")); return false; }
    Link(Array,TEXT("Position Array"),Points);
    Link(Assign,TEXT("Particles.RibbonWidth"),Width);
    const TCHAR* IndexPath=TEXT("/Niagara/DynamicInputs/Execution/ReturnExecIndex.ReturnExecIndex");
    if (!Dynamic(Override(Array,TEXT("Direct Array Index"),Int),IndexPath) ||
        !Dynamic(Override(Assign,TEXT("Particles.RibbonLinkOrder"),Int),IndexPath)) return false;
    FNiagaraEditorUtilities::AddEmitterToSystem(*System,*Emitter,Version,true);
    System->RequestCompile(true);
    System->WaitForCompilationComplete(false,false);
    return System->IsValid() && Save(System);
}
}
