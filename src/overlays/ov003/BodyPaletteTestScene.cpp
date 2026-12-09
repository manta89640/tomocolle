#include <nitro.h>
#include <nnsys.h>

#include "../../scene/MainProgram3d.h"

#include "BodyPaletteTestScene.h"

// Overlay 3: a test of the body model's palette (scene 3). Two copies of Mdl/Body/body000 stand side by side, one
// mounted as TG3 and one as TG4. A puts the palette file TG3:/body_c1.ntfp, its colour 1 made red, in the first
// one's palette; X makes colour 1 of its own palette cyan; B replaces its model with body001's; Y looks up each
// palette that its materials use, and does nothing with them. The pad turns the camera.

extern "C" const char gStr_TG3_body_imd_ov003[];
extern "C" const char gStr_TG4_body_imd[];
extern "C" const char gStr_TG3_ov003[];
extern "C" const char gStr_Mdl_Body_body000_3D_LZ_bin_ov003[];
extern "C" const char gStr_TG4_ov003[];
extern "C" const char data_ov003_02149f08[];
extern "C" const char gStr_TG3_body_c1_ntfp_ov003[];
extern "C" const char gStr_TG3_ov003_2[];
extern "C" const char gStr_TG3_ov003_3[];
extern "C" const char gStr_Mdl_Body_body001_3D_LZ_bin_ov003[];
extern "C" const char gStr_TG3_body_imd_ov003_2[];
extern "C" const char gStr_TG3_ov003_4[];
extern "C" const char gStr_TG4_ov003_2[];

void BodyPaletteTestScene::StartLoading() {
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_TG3_ov003, gStr_Mdl_Body_body000_3D_LZ_bin_ov003, 0);
    ArchiveManager_MountCompressed(&gArchiveManager, gStr_TG4_ov003, data_ov003_02149f08, 0);
}

// Not matched yet (79%): opt_propagation off gives light 0's block the original's registers (the light in ip, the
// colour in r3, 0 in r1 before the x reload), and the path through a local the first call's early `ldr r2`. What is
// left is scheduling: the order of the light's stores after the reload, and the argument set-up of the two Load calls
// and of the second SetModel, which change with unrelated code anywhere earlier in the function.
#pragma push
#pragma opt_propagation off
void BodyPaletteTestScene::Init() {
    VramManagers_Reset(&gVramManagerWork);
    gScreenControl.Show(1);
    gScreenControl.mUnknown48 = 1;
    gScreenControl.mUnknown48Changed = TRUE;
    G3X_SetClearColor(GX_RGB(15, 15, 15), 31, 0x7FFF, 63, FALSE);
    mCamera = &gCamera;
    Light *light = &gLights[0];
    u16 color = light->mColor;
    light->mDirection.x = 0xFFF;
    light->mEnabled = TRUE;
    fx16 x = light->mDirection.x;
    light->mDirection.x = x;
    light->mColor = color;
    light->mDirection.z = 0;
    light->mDirection.y = 0;
    const char *path = gStr_TG3_body_imd_ov003;
    ModelResources_SetModel(gModelResources, 0, path);
    mBody.Load(0, 0);
    ModelResources_SetModel(gModelResources, 1, gStr_TG4_body_imd);
    mSecondBody.Load(1, 0);
    mSecondBody.mPosition.x = -0x2000;
    NNS_GfdDumpLnkTexVramManager();
    NNS_GfdDumpLnkPlttVramManager();
}
#pragma pop

void BodyPaletteTestScene::Update() {
    if (gPadInput.mTrigger & PAD_BUTTON_A) {
        GXRgb *palette = (GXRgb *)ArchiveManager_GetFileByName(&gArchiveManager, gStr_TG3_body_c1_ntfp_ov003);
        palette[1] = GX_RGB(31, 0, 0);
        Model_QueuePalette(&mBody, palette, -1, -1);
    } else if (gPadInput.mTrigger & PAD_BUTTON_B) {
        ResourceSet_ReleaseFile(gModelResources, RESOURCE_BMD0);
        ArchiveManager_Unmount(&gArchiveManager, gStr_TG3_ov003_2);
        ArchiveManager_MountCompressed(
            &gArchiveManager, gStr_TG3_ov003_3, gStr_Mdl_Body_body001_3D_LZ_bin_ov003, 1
        );
        ModelResources_SetModel(gModelResources, 0, gStr_TG3_body_imd_ov003_2);
        Model_BindResource(&mBody, RESOURCE_BMD0, 0, 0);
        NNS_GfdDumpLnkTexVramManager();
        NNS_GfdDumpLnkPlttVramManager();
    } else if (gPadInput.mTrigger & PAD_BUTTON_Y) {
        NNSG3dResDict *dict;
        int i;
        NNSG3dResTex *textures = mBody.mResTex;
        NNSG3dResMat *materials = NNS_G3dGetMat(mBody.mResMdl);
        dict = (NNSG3dResDict *)((u8 *)materials + materials->ofsDictPlttToMatList);
        for (i = 0; i < dict->numEntry; i++) {
            NNS_G3dGetPlttDataByName(textures, NNS_G3dGetResNameByIdx(dict, i));
        }
    } else if (gPadInput.mTrigger & PAD_BUTTON_X) {
        NNSG3dResTex *textures = mBody.mResTex;
        GXRgb *palette = (GXRgb *)((u8 *)textures + textures->plttInfo.ofsPlttData);
        palette[1] = GX_RGB(0, 31, 31);
        Model_QueuePalette(&mBody, palette, -1, 4);
    } else {
        if (gPadInput.mHeld & PAD_KEY_RIGHT) {
            mCamera->mAngleY += 0x200;
        } else if (gPadInput.mHeld & PAD_KEY_LEFT) {
            mCamera->mAngleY -= 0x200;
        }
        if (gPadInput.mHeld & PAD_KEY_DOWN) {
            mCamera->mAngleX += 0x200;
        } else if (gPadInput.mHeld & PAD_KEY_UP) {
            mCamera->mAngleX -= 0x200;
        }
    }
}

void BodyPaletteTestScene::Draw() {
    mBody.Draw();
    mSecondBody.Draw();
}

void BodyPaletteTestScene::Exit() {
    ModelResources_ReleaseModel(gModelResources, 0);
    ModelResources_ReleaseModel(gModelResources, 1);
    ArchiveManager_Unmount(&gArchiveManager, gStr_TG3_ov003_4);
    ArchiveManager_Unmount(&gArchiveManager, gStr_TG4_ov003_2);
}
