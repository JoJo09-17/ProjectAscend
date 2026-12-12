#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendBuildUITestLibrary.generated.h"

/** Editor PIE verification only. Routes real Slate events; never sends native desktop input. */
UCLASS()
class PROJECTASCEND_API UAscendBuildUITestLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** True means a validated event was dispatched, not that an upgrade was selected. */
    UFUNCTION(BlueprintCallable, Category="Testing|UI")
    static bool SendBuildUIKey(FName KeyName, bool bDown = true);

    /** Paired non-repeating down/up; also releases correctly if confirming closes the modal. */
    UFUNCTION(BlueprintCallable, Category="Testing|UI")
    static bool PressBuildUIKey(FName KeyName);

    /** Gamepad analog input while a build modal actually owns Slate focus. */
    UFUNCTION(BlueprintCallable, Category="Testing|UI")
    static bool SendBuildUIAnalog(FName KeyName, float Value);

    /** PIE viewport only: exercise the real E/A routes; Y remains available for negative interaction checks. */
    UFUNCTION(BlueprintCallable, Category="Testing|UI")
    static bool SendPortalInteractionKey(FName KeyName, bool bDown = true);

    /** Journey PIE only: a bounded key whitelist for actual viewport and journey-menu input. */
    UFUNCTION(BlueprintCallable, Category="Testing|UI")
    static bool SendJourneyKey(FName KeyName, bool bDown = true);

    /** PIE-only offscreen scene + live UI capture. Writes PNG under Project/Saved/Screenshots. */
    UFUNCTION(BlueprintCallable, Category="Testing|UI")
    static bool CaptureBuildUIScreenshot(const FString& AbsolutePath);
};
