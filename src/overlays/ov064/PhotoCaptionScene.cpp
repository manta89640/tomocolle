#include "PhotoCaptionScene.h"

#include <string.h>
#include <wchar.h>

#include "../../scene/SceneHelpers.h"

extern "C" const char gStr_3BG_bg_nsc_ov064[];
extern "C" const char gStr_3BG_bg_ncg_ov064[];
extern "C" const char gStr_3BG_bg_ncl_ov064[];
extern "C" const char gStr_M00_BG_down_nsc_ov064[];
extern "C" const char gStr_M00_BG_down_ncg_ov064[];
extern "C" const char gStr_M00_BG_down_ncl_ov064[];
extern "C" const char gStr_M00_BG_up_nsc_ov064[];
extern "C" const char gStr_M00_BG_up_ncg_ov064[];
extern "C" const char gStr_TBM_tmd_minicontents_msg_JP_bmg_ov064[];
extern "C" const char gStr_3BG_ov064[];
extern "C" const char gStr_M00_ov064[];
extern "C" const char gStr_Scn_Scene_SceneTestNg149_LZ_bin[];
extern "C" const char gStr_TBM_ov064[];
extern "C" const char gStr_Msg_TmdMiniContentsMsgJP_LZ_bin_ov064[];
extern "C" const char gStr_3BG_ov064_2[];
extern "C" const char gStr_M00_ov064_2[];
extern "C" const char gStr_TBM_ov064_2[];

static const char *sPhotoArchivePattern = "Pht/pht00_LZ.bin";

extern "C" u8 gSceneScratch[0x70];

struct PhotoCaptions {
    wchar_t mFirst[11];
    wchar_t mSecond[21];
};

static inline ReturnButton *GetReturnButton(SpriteButton *button) {
    return reinterpret_cast<ReturnButton *>(button);
}

void PhotoCaptionScene::StartLoading() {
    int selected = MATH_Rand16(&gRandom, 50);
    u16 photo = selected;
    char path[20];
    strcpy(path, sPhotoArchivePattern);
    path[7] = '0' + photo % 100 / 10;
    path[8] = '0' + photo % 10;
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_3BG_ov064, path, 1);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_M00_ov064, gStr_Scn_Scene_SceneTestNg149_LZ_bin, 0);
    GetReturnButton(mButtons)->MountArchive();
    ArchiveManager_MountCompressed(
        &gArchiveManager, gStr_TBM_ov064, gStr_Msg_TmdMiniContentsMsgJP_LZ_bin_ov064, 0
    );
}

#pragma opt_dead_assignments off
void PhotoCaptionScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.mUnknown44 = 1;
    gScreenControl.mUnknown44Changed = TRUE;
    G3X_SetClearColor(GX_RGB(31, 31, 31), 31, 0x7FFF, 63, FALSE);

    ScreenLoader_LoadFile(&gScreenLoader, gStr_3BG_bg_nsc_ov064, 2, 0, 0, 0, 0, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, gStr_3BG_bg_ncg_ov064, 2, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, gStr_3BG_bg_ncl_ov064, 2, -1, -1, -1);
    ScreenLoader_LoadFile(&gScreenLoader, gStr_M00_BG_down_nsc_ov064, 0x100, 0, 0, 0, 0, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, gStr_M00_BG_down_ncg_ov064, 0x100, 0, 0, 0, -1);
    PaletteLoader_LoadFile(&gPaletteLoader, gStr_M00_BG_down_ncl_ov064, 0x100, -1, -1, -1);
    ScreenLoader_LoadFile(&gScreenLoader, gStr_M00_BG_up_nsc_ov064, 1, 0, 0, 0, 0, -1);
    VramTransferQueue_LoadFile(&gVramTransferQueue, gStr_M00_BG_up_ncg_ov064, 1, 0, 0, 0, -1);
    ScreenLoader_SetPriority(&gScreenLoader, 0x1000, 0);
    ScreenLoader_SetPriority(&gScreenLoader, 0x100, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 1, 1);
    ScreenLoader_SetPriority(&gScreenLoader, 2, 2);
    gScreenControl.Set(0x1103);

    GetReturnButton(mButtons)->Init(0x40, 0x1000, 10);
    mMessageFiles[0].Open(gStr_TBM_tmd_minicontents_msg_JP_bmg_ov064);
    int message = 0x79C + MATH_Rand16(&gRandom, 50) * 2;
    PhotoCaptions *captions = reinterpret_cast<PhotoCaptions *>(gSceneScratch);
    MI_CpuClear16(captions->mFirst, sizeof(captions->mFirst));
    wcsncpy(captions->mFirst, mMessageFiles[0].GetText(message), 10);
    MI_CpuClear16(captions->mSecond, sizeof(captions->mSecond));
    wcsncpy(captions->mSecond, mMessageFiles[0].GetText(message + 1), 20);
}

#pragma opt_dead_assignments reset

void PhotoCaptionScene::Update() {
    GetReturnButton(mButtons)->Update();
}

void PhotoCaptionScene::Draw() {
    GetReturnButton(mButtons)->Draw();
}

void PhotoCaptionScene::Exit() {
    GetReturnButton(mButtons)->UnmountArchive();
    ArchiveManager_Unmount(&gArchiveManager, gStr_3BG_ov064_2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_M00_ov064_2);
    ArchiveManager_Unmount(&gArchiveManager, gStr_TBM_ov064_2);
}
