#pragma once

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Templates/SharedPointer.h"

class SWidget;

TSharedRef<SWidget> MakeAscendGMPanel();
#endif
