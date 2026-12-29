#include "DynamicWeatherActor.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "DetailLayoutBuilder.h"
#include "DetailCategoryBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailCustomization.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

class FDWDetails final : public IDetailCustomization
{
public:
    virtual void CustomizeDetails(IDetailLayoutBuilder& Layout) override
    {
        TArray<TWeakObjectPtr<UObject>> Targets;
        Layout.GetObjectsBeingCustomized(Targets);
        if (Targets.Num()!=1) return;
        const TWeakObjectPtr<ADynamicWeatherActor> Actor=Cast<ADynamicWeatherActor>(Targets[0].Get());
        if (!Actor.IsValid() || Actor->IsTemplate()) return;
        auto& General=Layout.EditCategory(TEXT("General"),FText::GetEmpty(),ECategoryPriority::Important);
        const auto Hours=[Actor]()
        {
            if (!Actor.IsValid()) return 0.f;
            const auto* Time=Actor->Time.Get();
            return float((Time->Clock.DateTimeUTC+FTimespan::FromHours(Time->Location.TimeZoneOffsetHours)).GetTimeOfDay().GetTotalHours());
        };
        General.AddCustomRow(FText::FromString(TEXT("Local time")))
        .NameContent()[SNew(STextBlock).Text_Lambda([Hours]()
        {
            const int M=int(Hours()*60);
            return FText::FromString(FString::Printf(TEXT("現地時刻  %02d:%02d"),M/60,M%60));
        })]
        .ValueContent().MinDesiredWidth(190)
        [SNew(SSlider).MinValue(0.f).MaxValue(23.999f).Value_Lambda(Hours)
            .OnMouseCaptureBegin_Lambda([Actor](){if (Actor.IsValid()) Actor->Modify();})
            .OnValueChanged_Lambda([Actor](float T){if (Actor.IsValid()) Actor->SetTimeOfDay(T);})];
        General.AddCustomRow(FText::FromString(TEXT("Preview")))
        .WholeRowContent()
        [SNew(SButton).Text(FText::FromString(TEXT("Initial State から Initial Preset への遷移をプレビュー")))
            .IsEnabled_Lambda([Actor](){return Actor.IsValid() && Actor->InitialPreset!=nullptr;})
            .OnClicked_Lambda([Actor]()
            {
                if (Actor.IsValid())
                {
                    Actor->Modify();
                    Actor->bPreview=true;
                    Actor->ResumeWeather();
                    Actor->SetWeatherState(Actor->InitialState);
                    Actor->SetWeatherPreset(Actor->InitialPreset,-1);
                }
                return FReply::Handled();
            })];
    }
};

class FDynamicWeatherEditorModule final : public IModuleInterface
{
    virtual void StartupModule() override
    {
        auto& Properties=FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
        Properties.RegisterCustomClassLayout(TEXT("DynamicWeatherActor"),
            FOnGetDetailCustomizationInstance::CreateLambda([]()->TSharedRef<IDetailCustomization>{return MakeShared<FDWDetails>();}));
    }
    virtual void ShutdownModule() override
    {
        if (auto* Module=FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
            Module->UnregisterCustomClassLayout(TEXT("DynamicWeatherActor"));
    }
};
IMPLEMENT_MODULE(FDynamicWeatherEditorModule,DynamicWeatherEditor)
