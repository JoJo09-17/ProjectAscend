#include "Combat/Elements/AscendElementCrystal.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "AscendElementCrystal"

bool AAscendElementCrystal::InjectInteractionInput(UObject* WorldContext, bool bPressed)
{
#if WITH_EDITOR
	auto* PC = UGameplayStatics::GetPlayerController(WorldContext,0);
	auto* LP = PC ? PC->GetLocalPlayer() : nullptr;
	auto* Input = LP ? LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	auto* Action = LoadObject<UInputAction>(nullptr,TEXT("/Game/Input/Actions/IA_Jump"));
	if (Input && Action) { Input->InjectInputForAction(Action,FInputActionValue(bPressed),{},{}); return true; }
#endif
	return false;
}

AAscendElementCrystal::AAscendElementCrystal()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pedestal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pedestal"));
	Pedestal->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Pedestal->SetStaticMesh(Cylinder.Object);
	Pedestal->SetRelativeScale3D(FVector(1.05f,1.05f,.18f));
	Pedestal->SetRelativeLocation(FVector(0,0,9));
	Pedestal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrystalMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Crystal"));
	CrystalMesh->SetupAttachment(RootComponent);
	CrystalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label = CreateDefaultSubobject<UWidgetComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0,0,200));
	Label->SetWidgetSpace(EWidgetSpace::Screen);
	Label->SetDrawSize(FVector2D(310,70));
	Label->SetWidgetClass(UAscendElementCrystalWidget::StaticClass());
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AAscendElementCrystal::BuildCrystal()
{
	TArray<FVector> Vertices, Normals;
	TArray<int32> Indices;
	TArray<FVector2D> UV;
	auto Triangle = [&](FVector A, FVector B, FVector C)
	{
		const int32 Start = Vertices.Num();
		const FVector Normal = FVector::CrossProduct(B-A,C-A).GetSafeNormal();
		Vertices.Append({A,B,C}); Indices.Append({Start,Start+1,Start+2});
		Normals.Append({Normal,Normal,Normal}); UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(.5,1)});
	};
	for (int32 I=0; I<6; ++I)
	{
		const float A=I*UE_TWO_PI/6, B=(I+1)*UE_TWO_PI/6;
		const FVector LowA(32*FMath::Cos(A),32*FMath::Sin(A),42), LowB(32*FMath::Cos(B),32*FMath::Sin(B),42);
		const FVector HighA(27*FMath::Cos(A),27*FMath::Sin(A),106), HighB(27*FMath::Cos(B),27*FMath::Sin(B),106);
		Triangle(FVector(0,0,14),LowB,LowA);
		Triangle(LowA,LowB,HighB); Triangle(LowA,HighB,HighA);
		Triangle(HighA,HighB,FVector(0,0,158));
	}
	CrystalMesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);
	if (CrystalMaterial) { CrystalMesh->SetMaterial(0,CrystalMaterial); Pedestal->SetMaterial(0,CrystalMaterial); }
}

void AAscendElementCrystal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildCrystal();
}

void AAscendElementCrystal::BeginPlay()
{
	Super::BeginPlay();
	Label->InitWidget();
	if (auto* Widget = Cast<UAscendElementCrystalWidget>(Label->GetUserWidgetObject()))
	{
		Widget->Crystal = this;
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void AAscendElementCrystal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	CrystalMesh->AddLocalRotation(FRotator(0,22.f*DeltaSeconds,0));
	CrystalMesh->SetRelativeLocation(FVector(0,0,10.f + 6.f*FMath::Sin(GetWorld()->GetTimeSeconds()*1.5f)));
}

bool AAscendElementCrystal::IsInInteractionRange(const AAscendPlayerCharacter* Player) const
{
	if (!IsValid(Player) || Player->IsDead() || Element == EAscendElement::None || static_cast<uint8>(Element)>5) { return false; }
	const FVector Delta = Player->GetActorLocation()-GetActorLocation();
	if (Delta.SizeSquared2D()>FMath::Square(FMath::Clamp(InteractionRadius,50.f,500.f)) || FMath::Abs(Delta.Z)>180.f) { return false; }
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ElementCrystalInteraction),false,Player);
	Params.AddIgnoredActor(this);
	return !GetWorld()->LineTraceSingleByChannel(Hit,Player->GetActorLocation(),GetActorLocation()+FVector(0,0,90),ECC_Visibility,Params);
}

AAscendElementCrystal* AAscendElementCrystal::FindNearest(const AAscendPlayerCharacter* Player)
{
	if (!IsValid(Player) || !Player->GetWorld()) { return nullptr; }
	AAscendElementCrystal* Best = nullptr;
	float Distance = TNumericLimits<float>::Max();
	for (TActorIterator<AAscendElementCrystal> It(Player->GetWorld()); It; ++It)
	{
		if (!It->IsInInteractionRange(Player)) { continue; }
		const float D = FVector::DistSquared2D(Player->GetActorLocation(),It->GetActorLocation());
		if (D < Distance || (D == Distance && Best && It->GetFName().LexicalLess(Best->GetFName()))) { Best=*It; Distance=D; }
	}
	return Best;
}

bool AAscendElementCrystal::TryInteract(AAscendPlayerCharacter* Player)
{
	return HasAuthority() && IsInInteractionRange(Player) && Player->Elements && Player->Elements->SetElement(Element);
}

FText AAscendElementCrystal::GetCrystalName() const
{
	switch (Element)
	{
	case EAscendElement::Wind: return LOCTEXT("Wind","风之结晶");
	case EAscendElement::Thunder: return LOCTEXT("Thunder","雷之结晶");
	case EAscendElement::Water: return LOCTEXT("Water","水之结晶");
	case EAscendElement::Earth: return LOCTEXT("Earth","土之结晶");
	default: return LOCTEXT("Fire","火之结晶");
	}
}

FText AAscendElementCrystal::GetInteractionPrompt() const
{
	const auto* Player = Cast<AAscendPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
	if (!Player || FindNearest(Player)!=this) { return FText::GetEmpty(); }
	return Player->Elements && Player->Elements->GetElement()==Element
		? LOCTEXT("Selected","已选择") : LOCTEXT("Interact","[A] 选择元素");
}

TSharedRef<SWidget> UAscendElementCrystalWidget::RebuildWidget()
{
	return SNew(SVerticalBox)
	+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
	[SNew(STextBlock).Text_Lambda([this]() { return Crystal.IsValid() ? Crystal->GetCrystalName() : FText::GetEmpty(); })
		.Font(FCoreStyle::GetDefaultFontStyle("Bold",16)).ShadowOffset(FVector2D(1,1))
		.ColorAndOpacity_Lambda([this]() { return Crystal.IsValid() ? Crystal->CrystalColor : FLinearColor::White; })]
	+SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,6)
	[SNew(STextBlock).Text_Lambda([this]() { return Crystal.IsValid() ? Crystal->GetInteractionPrompt() : FText::GetEmpty(); })
		.Font(FCoreStyle::GetDefaultFontStyle("Bold",13)).ColorAndOpacity(FLinearColor::White).ShadowOffset(FVector2D(1,1))];
}
#undef LOCTEXT_NAMESPACE
