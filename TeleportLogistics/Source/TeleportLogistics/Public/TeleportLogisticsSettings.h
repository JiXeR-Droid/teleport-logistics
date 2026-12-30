#pragma once
#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "TeleportLogisticsSettings.generated.h"

/** Host-only marker policy; never changes transport or saved identities. */
struct FTeleportLogisticsMapPolicy
{
    bool Endpoints = false;
    bool Hubs = true;
    bool Personnel = true;
    int32 Limit = 500;
    FString Channel;
    bool operator==(const FTeleportLogisticsMapPolicy& Other) const
    {
        return Endpoints == Other.Endpoints && Hubs == Other.Hubs &&
            Personnel == Other.Personnel && Limit == Other.Limit && Channel == Other.Channel;
    }
};

/** Local interface preferences and explicitly host-authoritative map settings. */
UCLASS()
class TELEPORTLOGISTICS_API UTeleportLogisticsConfig : public UModConfiguration
{
    GENERATED_BODY()
  public:
    UTeleportLogisticsConfig();
    static FTeleportLogisticsMapPolicy MapPolicy(const UObject *Context);
    /** Update the host's live config; the authoritative subsystem applies it on its next poll. */
    static bool SetMapPolicy(const UObject *Context, const FTeleportLogisticsMapPolicy &Policy);

    /** Seconds between snapshot polls while an interaction window is open. */
    static float RefreshSeconds(const UObject *Context);
    /** Whether the look-at panel names the channel and route. */
    static bool ShowRouteInLookAt(const UObject *Context);
    /** Whether flushing a fluid endpoint asks for confirmation first. */
    static bool ConfirmFluidFlush(const UObject *Context);
    /** Whether endpoints write their throughput to the log once a second. */
    static bool LogThroughput(const UObject *Context);
    /** Whether this key press should close a window: E, with "Close windows with E" on,
     *  and no text field focused. */
    /** Whether "Close windows with E" is on. */
    static bool CloseWithE(const UObject *Context);
    static bool IsCloseKey(const UObject *Context, const struct FKeyEvent &Key);
    /** The "Show in the Logistics build menu tab" setting, or null before SML has loaded it. */
    static class UConfigPropertyBool *LogisticsTabSetting(const class UGameInstance *Instance);
};
