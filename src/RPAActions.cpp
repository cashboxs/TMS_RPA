// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#include "RPAPCH.h"
#include "RPAActions.h"

bool SunCycleMoveWithinLimits(float movedSeconds,float movedDistance)
{
    return movedSeconds<3.f && movedDistance<=300.f;
}
