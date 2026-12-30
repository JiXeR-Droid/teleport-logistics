#include "TeleportLogisticsSettings.h"

#include "TeleportLogisticsLog.h"
#include "Configuration/ConfigManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Configuration/Properties/ConfigPropertyBool.h"
#include "Configuration/Properties/ConfigPropertyFloat.h"
#include "Configuration/Properties/ConfigPropertyString.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/WidgetExtension/CP_Float.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"

namespace
{
const TCHAR *RefreshKey = TEXT("RefreshSeconds");
const TCHAR *RouteKey = TEXT("ShowRouteInLookAt");
const TCHAR *ConfirmKey = TEXT("ConfirmFluidFlush");
const TCHAR *ThroughputKey = TEXT("LogThroughput");
const TCHAR *CloseWithEKey = TEXT("CloseWithE");
const TCHAR *LogisticsTabKey = TEXT("LogisticsTab");

FConfigId ConfigId()
{
    return FConfigId{TEXT("TeleportLogistics"), FString()};
}

UConfigPropertySection *RootSectionFor(const UGameInstance *Instance)
{
    auto *Manager = Instance ? Instance->GetSubsystem<UConfigManager>() : nullptr;
    return Manager ? Manager->GetConfigurationRootSection(ConfigId()) : nullptr;
}

UConfigPropertySection *RootSectionFor(const UObject *Context)
{
    const UWorld *World = Context ? Context->GetWorld() : nullptr;
    return RootSectionFor(World ? World->GetGameInstance() : nullptr);
}

template <typename PropertyType> PropertyType *Property(const UObject *Context, const TCHAR *Key)
{
    if (auto *Section = RootSectionFor(Context))
        if (auto *Found = Section->SectionProperties.Find(Key))
            return Cast<PropertyType>(*Found);
    return nullptr;
}

// SML implements CreateEditorWidget only on its Blueprint property subclasses; the
// native UConfigProperty returns NULL, so a configuration assembled from the native
// classes serialises correctly and then draws an empty panel. Build the properties
// from the Blueprint classes instead. Loading them here is safe because SML is a
// hard plugin dependency, so its content is mounted before this CDO is constructed.
template <typename PropertyType> UClass *WidgetCapableClass(const TCHAR *AssetPath)
{
    static ConstructorHelpers::FClassFinder<PropertyType> Found(AssetPath);
    if (Found.Succeeded())
        return Found.Class;
    UE_LOG(LogTeleportLogistics, Error,
           TEXT("TeleportLogistics: %s unavailable; settings will not be editable in the menu"),
           AssetPath);
    return PropertyType::StaticClass();
}
} // namespace

UTeleportLogisticsConfig::UTeleportLogisticsConfig()
{
    ConfigId = ::ConfigId();
    DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigName", "Teleport Logistics");
    Description = NSLOCTEXT("TeleportLogistics", "ConfigDescription",
                            "Interface preferences. Map settings apply to everyone on the host. "
                            "No settings here change transport, power draw or travel timings.");

    const TCHAR *Properties = TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/");
    auto *Section = Cast<UConfigPropertySection>(
        CreateDefaultSubobject(TEXT("RootSection"), UConfigPropertySection::StaticClass(),
                               WidgetCapableClass<UConfigPropertySection>(
                                   *(FString(Properties) + TEXT("BP_ConfigPropertySection"))),
                               true, false));
    // Settings are owned by the section, not by this: SML copies only what the section owns, and
    // a setting finds its way to SML's save through its owners. As this config's own subobjects
    // they changed for the session but were never saved.
    const auto Make = [Section](const TCHAR *Name, UClass *Concrete) {
        return NewObject<UConfigProperty>(Section, Concrete, Name,
                                          Section->GetMaskedFlags(RF_PropagateToSubObjects));
    };
    // SML's section widget defaults to a horizontal list, which runs off the screen.
    if (auto *Layout = Cast<UCP_Section>(Section))
        Layout->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
    UClass *const FloatClass = WidgetCapableClass<UConfigPropertyFloat>(
        *(FString(Properties) + TEXT("BP_ConfigPropertyFloat")));
    UClass *const BoolClass = WidgetCapableClass<UConfigPropertyBool>(
        *(FString(Properties) + TEXT("BP_ConfigPropertyBool")));

    auto *Refresh = Cast<UConfigPropertyFloat>(
        Make(TEXT("RefreshSeconds"), FloatClass));
    Refresh->DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigRefreshName", "Window refresh interval");
    Refresh->Tooltip = NSLOCTEXT("TeleportLogistics", "ConfigRefresh",
                                 "Seconds between refreshes of an open window, from 0.5 to 2. Your own "
                                 "changes and page turns still show at once. Raise it on a large network "
                                 "if the interface costs you frames.");
    if (auto *Slider = Cast<UCP_Float>(Refresh))
    {
        Slider->WidgetType = ECP_FloatWidgetType::CPF_Slider;
        // The floor bounds the snapshot traffic each open window sends.
        Slider->MinValue = 0.5f;
        Slider->MaxValue = 2.f;
    }
    Refresh->DefaultValue = 1.f;
    Refresh->Value = Refresh->DefaultValue;
    Section->SectionProperties.Add(RefreshKey, Refresh);

    auto *Route = Cast<UConfigPropertyBool>(
        Make(TEXT("ShowRouteInLookAt"), BoolClass));
    Route->DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigRouteName", "Show route when looking at a building");
    Route->Tooltip = NSLOCTEXT("TeleportLogistics", "ConfigRoute",
                               "Name the channel and route in the look-at panel.");
    Route->DefaultValue = true;
    Route->Value = Route->DefaultValue;
    Section->SectionProperties.Add(RouteKey, Route);

    auto *Confirm = Cast<UConfigPropertyBool>(
        Make(TEXT("ConfirmFluidFlush"), BoolClass));
    Confirm->DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigConfirmName", "Confirm before flushing fluid");
    Confirm->Tooltip = NSLOCTEXT("TeleportLogistics", "ConfigConfirm",
                                 "Ask before discarding a fluid endpoint's buffer. Taking items back is never "
                                 "destructive, so it is never confirmed.");
    Confirm->DefaultValue = true;
    Confirm->Value = Confirm->DefaultValue;
    Section->SectionProperties.Add(ConfirmKey, Confirm);

    auto *Throughput = Cast<UConfigPropertyBool>(
        Make(TEXT("LogThroughput"), BoolClass));
    Throughput->DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigThroughputName", "Log endpoint throughput");
    Throughput->Tooltip = NSLOCTEXT("TeleportLogistics", "ConfigThroughput",
                                    "Write each endpoint's items or fluid per minute to FactoryGame.log once a "
                                    "second, for troubleshooting. In multiplayer only the host's setting counts.");
    Throughput->DefaultValue = false;
    Throughput->Value = Throughput->DefaultValue;
    Section->SectionProperties.Add(ThroughputKey, Throughput);

    auto *CloseWithE = Cast<UConfigPropertyBool>(
        Make(TEXT("CloseWithE"), BoolClass));
    CloseWithE->DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigCloseWithEName", "Close windows with E");
    CloseWithE->Tooltip = NSLOCTEXT("TeleportLogistics", "ConfigCloseWithE",
                                    "Press E to close a teleporter window, as well as Esc. E still types "
                                    "normally while a text field is selected.");
    CloseWithE->DefaultValue = true;
    CloseWithE->Value = CloseWithE->DefaultValue;
    Section->SectionProperties.Add(CloseWithEKey, CloseWithE);

    auto *LogisticsTab = Cast<UConfigPropertyBool>(
        Make(TEXT("LogisticsTab"), BoolClass));
    LogisticsTab->DisplayName = NSLOCTEXT("TeleportLogistics", "ConfigLogisticsTabName", "Show in the Logistics build menu tab");
    LogisticsTab->Tooltip = NSLOCTEXT("TeleportLogistics", "ConfigLogisticsTab",
                                      "Off: the teleporters have their own Teleporter tab in the build menu.\n\nOn: they "
                                      "move to the end of the Logistics tab, after the vanilla conveyors and pipes.");
    LogisticsTab->DefaultValue = false;
    LogisticsTab->Value = LogisticsTab->DefaultValue;
    Section->SectionProperties.Add(LogisticsTabKey, LogisticsTab);

    // These settings are read only by the authoritative world. The host can
    // change them in Mod settings even while the map is closed.
    const auto AddMapToggle = [&](const TCHAR *Key, const FText &Name, const FText &Tip, bool Default) {
        auto *Toggle = Cast<UConfigPropertyBool>(Make(Key, BoolClass));
        Toggle->DisplayName = Name;
        Toggle->Tooltip = Tip;
        Toggle->DefaultValue = Default;
        Toggle->Value = Default;
        Section->SectionProperties.Add(Key, Toggle);
    };
    AddMapToggle(TEXT("MapEndpoints"), INVTEXT("Map: item and fluid teleporters (host)"),
        INVTEXT("Register actual map markers for item and fluid endpoints. Off removes them without changing logistics."), false);
    AddMapToggle(TEXT("MapHubs"), INVTEXT("Map: logistics hubs (host)"),
        INVTEXT("Show logistics hubs within the selected channel and shared marker limit."), true);
    AddMapToggle(TEXT("MapPersonnel"), INVTEXT("Map: personnel teleporters (host)"),
        INVTEXT("Show personnel teleporters independently of logistics endpoints and hubs."), true);
    auto *Limit = Cast<UConfigPropertyFloat>(Make(TEXT("MapMarkerLimit"), FloatClass));
    Limit->DisplayName = INVTEXT("Map: maximum logistics markers (host)");
    Limit->Tooltip = INVTEXT("Shared limit for hubs and endpoints, rounded to a whole number. Hubs take priority. Start at 500 or lower.");
    if (auto *Slider = Cast<UCP_Float>(Limit))
    {
        Slider->WidgetType = ECP_FloatWidgetType::CPF_Slider;
        Slider->MinValue = 0.f;
        Slider->MaxValue = 1000.f;
    }
    Limit->DefaultValue = 500.f;
    Limit->Value = Limit->DefaultValue;
    Section->SectionProperties.Add(TEXT("MapMarkerLimit"), Limit);

    auto *Channel = Cast<UConfigPropertyString>(Make(TEXT("MapChannel"),
        WidgetCapableClass<UConfigPropertyString>(*(FString(Properties) + TEXT("BP_ConfigPropertyString")))));
    Channel->DisplayName = INVTEXT("Map: filter logistics by hub name (host)");
    Channel->Tooltip = INVTEXT("Blank means all networks. Enter the exact hub name or Default. Case insensitive. Personnel are unaffected.");
    Channel->DefaultValue = FString();
    Channel->Value = Channel->DefaultValue;
    Section->SectionProperties.Add(TEXT("MapChannel"), Channel);
    RootSection = Section;
}

FTeleportLogisticsMapPolicy UTeleportLogisticsConfig::MapPolicy(const UObject *Context)
{
    FTeleportLogisticsMapPolicy Policy;
    const auto Read = [Context](const TCHAR *Key, bool Default) {
        const auto *Value = Property<UConfigPropertyBool>(Context, Key);
        return Value ? Value->Value : Default;
    };
    Policy.Endpoints = Read(TEXT("MapEndpoints"), false);
    Policy.Hubs = Read(TEXT("MapHubs"), true);
    Policy.Personnel = Read(TEXT("MapPersonnel"), true);
    if (const auto *Limit = Property<UConfigPropertyFloat>(Context, TEXT("MapMarkerLimit")))
        if (FMath::IsFinite(Limit->Value))
            Policy.Limit = FMath::RoundToInt(FMath::Clamp(Limit->Value, 0.f, 1000.f));
    if (const auto *Channel = Property<UConfigPropertyString>(Context, TEXT("MapChannel")))
        Policy.Channel = Channel->Value.TrimStartAndEnd();
    return Policy;
}

bool UTeleportLogisticsConfig::SetMapPolicy(const UObject *Context, const FTeleportLogisticsMapPolicy &Policy)
{
    const UWorld *World = Context ? Context->GetWorld() : nullptr;
    if (!World || World->GetNetMode() == NM_Client)
        return false;
    auto *Instance = World->GetGameInstance();
    auto *Manager = Instance ? Instance->GetSubsystem<UConfigManager>() : nullptr;
    auto *Endpoints = Property<UConfigPropertyBool>(Context, TEXT("MapEndpoints"));
    auto *Hubs = Property<UConfigPropertyBool>(Context, TEXT("MapHubs"));
    auto *Personnel = Property<UConfigPropertyBool>(Context, TEXT("MapPersonnel"));
    auto *Limit = Property<UConfigPropertyFloat>(Context, TEXT("MapMarkerLimit"));
    auto *Channel = Property<UConfigPropertyString>(Context, TEXT("MapChannel"));
    if (!Manager || !Endpoints || !Hubs || !Personnel || !Limit || !Channel)
        return false;
    // Change only the map preferences. Transport buffers and saved route IDs are untouched.
    Endpoints->Value = Policy.Endpoints;
    Hubs->Value = Policy.Hubs;
    Personnel->Value = Policy.Personnel;
    Limit->Value = static_cast<float>(FMath::Clamp(Policy.Limit, 0, 1000));
    Channel->Value = Policy.Channel.TrimStartAndEnd();
    Manager->MarkConfigurationDirty(::ConfigId());
    return true;
}

float UTeleportLogisticsConfig::RefreshSeconds(const UObject *Context)
{
    const auto *Found = Property<UConfigPropertyFloat>(Context, RefreshKey);
    // Clamped, so a value saved under the old 0.1 minimum rises to the floor.
    return Found ? FMath::Clamp(Found->Value, 0.5f, 2.0f) : 1.f;
}

bool UTeleportLogisticsConfig::ShowRouteInLookAt(const UObject *Context)
{
    const auto *Found = Property<UConfigPropertyBool>(Context, RouteKey);
    return Found ? Found->Value : true;
}

bool UTeleportLogisticsConfig::ConfirmFluidFlush(const UObject *Context)
{
    const auto *Found = Property<UConfigPropertyBool>(Context, ConfirmKey);
    return Found ? Found->Value : true;
}

bool UTeleportLogisticsConfig::LogThroughput(const UObject *Context)
{
    const auto *Found = Property<UConfigPropertyBool>(Context, ThroughputKey);
    return Found && Found->Value;
}

bool UTeleportLogisticsConfig::IsCloseKey(const UObject *Context, const FKeyEvent &Key)
{
    // Held E repeats; the press that opened the window must not close it.
    if (Key.GetKey() != EKeys::E || Key.IsRepeat())
        return false;
    if (!CloseWithE(Context))
        return false;
    // A route or label field takes E as text. Text boxes focus an inner SEditableText.
    const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(Key.GetUserIndex());
    return !Focused || (Focused->GetType() != TEXT("SEditableText") && Focused->GetType() != TEXT("SMultiLineEditableText"));
}

bool UTeleportLogisticsConfig::CloseWithE(const UObject *Context)
{
    const auto *Found = Property<UConfigPropertyBool>(Context, CloseWithEKey);
    return !Found || Found->Value;
}

UConfigPropertyBool *UTeleportLogisticsConfig::LogisticsTabSetting(const UGameInstance *Instance)
{
    auto *Section = RootSectionFor(Instance);
    auto *Found = Section ? Section->SectionProperties.Find(LogisticsTabKey) : nullptr;
    return Found ? Cast<UConfigPropertyBool>(*Found) : nullptr;
}
