#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookWidget.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UAscendMagicScrollComponent::ToggleSpellbook()
{
    if (SpellbookWidget) { CloseSpellbook(); return; }
    auto* Pawn = Cast<APawn>(GetOwner());
    auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (!IsEnabled() || !PC || !PC->IsLocalController()) { return; }
    if (auto* Spellbook = GetSpellbook(); Spellbook && !Spellbook->IsReady()) { Spellbook->InitializeBook(Catalog); }
    RefreshDiscoveryRewards(); // Recover a reward write interrupted after the journey victory was saved.
    RefreshPassiveBonuses();
    // Camp and pause menus release their own input capture before entering the spellbook.
    if (auto* Director = AAscendJourneyDirector::FindDirector(this); Director && Director->GetMenu() != EAscendJourneyMenu::None) { return; }
    SpellbookWidget = CreateWidget<UAscendSpellbookWidget>(PC);
    if (!SpellbookWidget) { return; }
    SpellbookWidget->Magic = this;
    SpellbookWidget->SetIsFocusable(true);
    SpellbookWidget->AddToViewport(160);
}

void UAscendMagicScrollComponent::CloseSpellbook()
{
    if (!SpellbookWidget) { return; }
    auto* Widget = SpellbookWidget.Get();
    SpellbookWidget = nullptr;
    Widget->ReleaseInput();
    Widget->RemoveFromParent();
}
