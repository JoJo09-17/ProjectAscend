#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/AscendCombatHUDWidget.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendHUDCooldownDisplayTest,"Ascend.UI.HUD.CooldownDisplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendHUDCooldownDisplayTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("A last fraction of a second must never say ready or zero"),UAscendCombatHUDWidget::FormatCooldown(.001f),FString(TEXT("0.1")));
    TestEqual(TEXT("Sub-ten seconds show tenths rounded away from early readiness"),UAscendCombatHUDWidget::FormatCooldown(3.21f),FString(TEXT("3.3")));
    TestEqual(TEXT("Long timers round up to full seconds"),UAscendCombatHUDWidget::FormatCooldown(14.2f),FString(TEXT("15")));
    TestTrue(TEXT("Expired timer has no text"),UAscendCombatHUDWidget::FormatCooldown(0.f).IsEmpty());
    TestTrue(TEXT("Invalid timer has no text"),UAscendCombatHUDWidget::FormatCooldown(std::numeric_limits<float>::quiet_NaN()).IsEmpty());
    TestEqual(TEXT("Ring represents half of the live cooldown"),UAscendCombatHUDWidget::CooldownFraction(2.5f,5.f),.5f);
    TestEqual(TEXT("Zero cooldown cannot divide by zero"),UAscendCombatHUDWidget::CooldownFraction(2.f,0.f),0.f);
    TestEqual(TEXT("Refreshed cooldown cannot overflow the ring"),UAscendCombatHUDWidget::CooldownFraction(12.f,10.f),1.f);
    return true;
}
#endif
