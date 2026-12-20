#include "stdafx_ao.h"
#include "Function.hpp"
#include "ScreenClipper.hpp"
#include "stdlib.hpp"
#include "Game.hpp"
#include "PsxDisplay.hpp"
#if NETPLAY_COOP
#include "CoopState.hpp"
#include "../AliveLibCommon/Netplay/ClipRect.hpp"
#endif

#undef min
#undef max

namespace AO {

BaseGameObject* ScreenClipper::Vdtor_40BF40(u32 flags)
{
    dtor_40BDE0();
    if (flags & 1)
    {
        ao_delete_free_447540(this);
    }
    return this;
}

BaseGameObject* ScreenClipper::dtor_40BDE0()
{
    SetVTable(this, 0x4BA428);
    gObjList_drawables_504618->Remove_Item(this);
    return dtor_487DF0();
}

void ScreenClipper::VRender_40BEB0(PrimHeader** ppOt)
{
    PSX_RECT clipRect = {};

    clipRect.x = field_30_rect.x;
    clipRect.y = field_30_rect.y;
    clipRect.w = field_30_rect.w - field_30_rect.x;
    clipRect.h = field_30_rect.h - field_30_rect.y;

#if NETPLAY_COOP
    // COOP: Im freien Modus kann der Besitzer des Clippers (Vogelportal) in einer Zelle neben der Kamera liegen; sein
    // Rechteck liegt dann ausserhalb des Bildes, und der Software-Renderer schreibt ungeprueft vor/hinter den
    // Bildspeicher. Nur die Darstellung wird begrenzt, field_30_rect bleibt unveraendert. Rechtecke im Bild (auch die
    // anfangs leeren der Kamerawechsel-Blenden) bleiben wie im Original.
    if (CoopFreeRoam()
        && (field_30_rect.x < 0 || field_30_rect.y < 0 || field_30_rect.w > 640 || field_30_rect.h > gPsxDisplay_504C78.field_2_height
            || field_30_rect.x > 640 || field_30_rect.y > gPsxDisplay_504C78.field_2_height || field_30_rect.w < 0 || field_30_rect.h < 0))
    {
        const ClipEdges clamped = ClampClipToScreen(ClipEdges{field_30_rect.x, field_30_rect.y, field_30_rect.w, field_30_rect.h},
                                                    640, gPsxDisplay_504C78.field_2_height);
        clipRect.x = static_cast<s16>(clamped.mLeft);
        clipRect.y = static_cast<s16>(clamped.mTop);
        clipRect.w = static_cast<s16>(clamped.mRight - clamped.mLeft);
        clipRect.h = static_cast<s16>(clamped.mBottom - clamped.mTop);
    }
#endif

    if (gPsxDisplay_504C78.field_A_buffer_index)
    {
        // Move to the lower buffer if not using the top buffer
        clipRect.y += gPsxDisplay_504C78.field_2_height;
    }

    Prim_PrimClipper* pClipper = &field_10_clippers[gPsxDisplay_504C78.field_A_buffer_index];
    Init_PrimClipper_495FD0(pClipper, &clipRect);
    OrderingTable_Add_498A80(OtLayer(ppOt, field_38_ot_layer), &pClipper->mBase);
}

void ScreenClipper::VUpdate()
{
    // Empty
}

void ScreenClipper::VScreenChanged()
{
    // Empty
}

void ScreenClipper::VRender(PrimHeader** ppOt)
{
    VRender_40BEB0(ppOt);
}

BaseGameObject* ScreenClipper::VDestructor(s32 flags)
{
    return Vdtor_40BF40(flags);
}

ScreenClipper* ScreenClipper::ctor_40BD60(PSX_Point xy, PSX_Point wh, Layer layer)
{
    ctor_487E10(1);

    SetVTable(this, 0x4BA428);
    field_4_typeId = Types::eScreenClipper_78;

    field_6_flags.Set(Options::eUpdateDuringCamSwap_Bit10);
    field_6_flags.Set(Options::eDrawable_Bit4);

    field_30_rect.x = xy.field_0_x;
    field_30_rect.y = xy.field_2_y;

    field_30_rect.w = wh.field_0_x;
    field_30_rect.h = wh.field_2_y;

    field_38_ot_layer = layer;

    gObjList_drawables_504618->Push_Back(this);
    return this;
}

void ScreenClipper::Update_Clip_Rect_40BE40(PSX_Point xy, PSX_Point wh)
{
    field_30_rect.x = std::min(xy.field_0_x, field_30_rect.x);
    field_30_rect.y = std::min(xy.field_2_y, field_30_rect.y);

    field_30_rect.w = std::max(wh.field_0_x, field_30_rect.w);
    field_30_rect.h = std::max(wh.field_2_y, field_30_rect.h);
}

} // namespace AO
