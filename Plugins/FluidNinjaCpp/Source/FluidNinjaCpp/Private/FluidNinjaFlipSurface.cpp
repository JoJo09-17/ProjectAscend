#include "FluidNinjaWaterSimulation.h"
#include "FluidNinjaWaterPreset.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Interfaces/IPluginManager.h"
#include "WebBrowserModule.h"
#include "IWebBrowserSingleton.h"
#include "IWebBrowserWindow.h"
#include "TextureResource.h"
#include "Misc/FileHelper.h"
#include "Misc/Base64.h"
#include "JsonObjectConverter.h"
#include "RHICommandList.h"


namespace
{
constexpr int32 SurfaceWidth = 800, SurfaceHeight = 360;
FString SurfaceSettings(const UFluidNinjaWaterPreset& Preset)
{
    const TCHAR* Look = Preset.FlipLook == EFluidNinjaFlipLook::Mint ? TEXT("mint") :
        Preset.FlipLook == EFluidNinjaFlipLook::Azure ? TEXT("toon") : TEXT("real");
    TSharedRef<FJsonObject> State = MakeShared<FJsonObject>();
    State->SetStringField(TEXT("material"), Look);
    State->SetBoolField(TEXT("heldFrames"), Preset.bFlipHeldFrames);
    TSharedRef<FJsonObject> Params = MakeShared<FJsonObject>();
    FJsonObjectConverter::UStructToJsonObject(FFluidNinjaFlipControls::StaticStruct(), &Preset.FlipSurface, Params, 0, 0);
    State->SetObjectField(TEXT("params"), Params);
    TSharedRef<FJsonObject> Colors = MakeShared<FJsonObject>();
    auto AddPalette = [&](const TCHAR* Name, const TMap<FString,FColor>& Palette)
    {
        TSharedRef<FJsonObject> Entries = MakeShared<FJsonObject>();
        for (const auto& Entry : Palette)
            Entries->SetStringField(Entry.Key, TEXT("#") + Entry.Value.ToHex().Left(6));
        Colors->SetObjectField(Name, Entries);
    };
    AddPalette(TEXT("toon"), Preset.AzureColors);
    AddPalette(TEXT("mint"), Preset.MintColors);
    State->SetObjectField(TEXT("colors"), Colors);
    FString Result;
    auto Writer = TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result);
    FJsonSerializer::Serialize(State,Writer);
    return Result;
}
}

bool UFluidNinjaWaterSimulation::InitializeSurface(UStaticMeshComponent*)
{
    FString Page;
    const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("FluidNinjaCpp"));
    if (!Plugin || !FFileHelper::LoadFileToString(Page, *(Plugin->GetBaseDir()/TEXT("Resources/Flip/WaterSurface.html"))))
        return false;
    auto* Browser = IWebBrowserModule::Get().GetSingleton();
    if (!Browser) return false;
    FCreateBrowserWindowSettings Options;
    FTCHARToUTF8 Utf8(*Page);
    Options.InitialURL = TEXT("data:text/html;charset=utf-8;base64,") + FBase64::Encode(reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length());
    Options.bUseTransparency = true;
    Options.BackgroundColor = FColor::Transparent;
    Options.BrowserFrameRate = 60;
    SurfaceWindow = Browser->CreateBrowserWindow(Options);
    if (!SurfaceWindow) return false;
    SurfaceWindow->OnConsoleMessage().BindLambda([](const FString& Message,const FString&,int32 Line,EWebBrowserConsoleLogSeverity Severity){
        if (Severity==EWebBrowserConsoleLogSeverity::Error) UE_LOG(LogTemp,Error,TEXT("FLIP surface line %d: %s"),Line,*Message);
    });
    SurfaceWindow->SetViewportSize(FIntPoint(SurfaceWidth,SurfaceHeight));
    SurfaceBuffer = NewObject<UTextureRenderTarget2D>(this);
    SurfaceBuffer->RenderTargetFormat = RTF_RGBA8_SRGB;
    SurfaceBuffer->ClearColor = FLinearColor::Transparent;
    SurfaceBuffer->InitCustomFormat(SurfaceWidth, SurfaceHeight, PF_B8G8R8A8, false);
    SurfaceBuffer->UpdateResourceImmediate(true);
    auto* Sink = NewObject<UFluidNinjaSurfaceUpload>();
    Sink->Target = SurfaceBuffer;
    SurfaceWindow->BindUObject(TEXT("flipsurface"), Sink);
    auto* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
    if (!Base) return false;
    Material = UMaterialInstanceDynamic::Create(Base,this);
    Material->SetTextureParameterValue(TEXT("SlateUI"),SurfaceBuffer);
    return true;
}

void UFluidNinjaWaterSimulation::QueueSurfaceTrace(int32 Id,FVector2D From,FVector2D To,FVector2D Velocity)
{
    if (!SurfaceWindow || From.ContainsNaN() || To.ContainsNaN() || Velocity.ContainsNaN()) return;
    if (!SurfaceInputs.IsEmpty()) SurfaceInputs += TEXT(",");
    SurfaceInputs += FString::Printf(TEXT("[%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g]"),
        Id,From.X,From.Y,To.X,To.Y,Velocity.X,Velocity.Y);
}

void UFluidNinjaWaterSimulation::AdvanceSurface(float Dt)
{
    SurfaceWindow->SetViewportSize(FIntPoint(SurfaceWidth, SurfaceHeight));
    const bool HasInput = !SurfaceInputs.IsEmpty();
    if (!HasInput && !bSurfaceActive && QueuedFrames.IsEmpty()) return;
    bSurfaceActive = true;
    const FString Frame = FString::Printf(TEXT("window.flipFrame(%.17g,[%s]);"),Dt,*SurfaceInputs);
    SurfaceInputs.Reset();
    if (SurfaceWindow->GetDocumentLoadingState()!=EWebBrowserDocumentState::Completed)
    {
        if (QueuedFrames.Len()<262144) QueuedFrames+=Frame;
        return;
    }
    FString Settings = SurfaceSettings(*Preset);
    FString Commands;
    if (LastSettings!=Settings)
    {
        Commands = TEXT("window.flipSettings(")+Settings+TEXT(");");
        LastSettings=MoveTemp(Settings);
    }
    SurfaceWindow->ExecuteJavascript(Commands+QueuedFrames+Frame);
    QueuedFrames.Reset();
}

UTextureRenderTarget2D* UFluidNinjaWaterSimulation::GetSurfaceBuffer()
{
    return SurfaceBuffer;
}

void UFluidNinjaSurfaceUpload::Upload(int32 X, int32 Y, int32 W, int32 H, const FString& Bytes)
{
    if (!Target.IsValid() || W <= 0 || H <= 0 || W > SurfaceWidth || H > SurfaceHeight ||
        X < 0 || Y < 0 || X > SurfaceWidth-W || Y > SurfaceHeight-H ||
        Bytes.Len() != ((W*H*4+2)/3)*4) return;
    TArray<uint8> Data;
    if (!FBase64::Decode(Bytes, Data) || Data.Num() != W*H*4) return;
    auto* Resource = Target->GameThread_GetRenderTargetResource();
    ENQUEUE_RENDER_COMMAND(UploadFlipSurface)([Resource, X, Y, W, H, Data=MoveTemp(Data)](FRHICommandListImmediate& Cmd)
    {
        if (FRHITexture* Texture = Resource->GetRenderTargetTexture())
            Cmd.UpdateTexture2D(Texture, 0, FUpdateTextureRegion2D(X,Y,0,0,W,H), W*4, Data.GetData());
    });
}

void UFluidNinjaWaterSimulation::ResetSurface()
{
    SurfaceInputs.Reset(); QueuedFrames.Reset(); bSurfaceActive=false;
    if (SurfaceWindow) SurfaceWindow->ExecuteJavascript(TEXT("window.flipReset && window.flipReset();"));
}
void UFluidNinjaWaterSimulation::BeginDestroy()
{
    if (SurfaceWindow){SurfaceWindow->CloseBrowser(true);SurfaceWindow.Reset();}
    Super::BeginDestroy();
}
