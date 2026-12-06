#ifndef SCENE_SCENEHELPERS_H
#define SCENE_SCENEHELPERS_H

#include "MainProgram3d.h"
#include "character/CharacterSpeechTexts.h"
#include "SceneCast.h"
#include "FaceCast.h"
#include "SceneRoom.h"

// The main program's helpers that the scene overlays share (src/scene/SceneHelpers.cpp, 0x0204E4B4 to 0x0204FC74):
// the speech texts of a character, numbers read out, the characters a scene shows with their bodies (SceneCast,
// called by the overlays 7 to 63) or as faces (FaceCast), the back button (ReturnButton), the room of a scene
// (SceneRoom) and the Mii news screen's background and button.
//
// The names are descriptive, not the original: no name of these classes survives in the ROM.

// Fills text with the reading of a number from 0 to 9999 in the synthesizer's notation ("レイ" for 0)
void MakeNumberReading(wchar_t *text, int number);
// Fills text with a number as digits (at most 9999)
void MakeNumberText(wchar_t *text, int number);

// --- The characters a scene shows ---

// SceneCast: src/scene/SceneCast.h

// FaceCast: src/scene/FaceCast.h

// --- The back button ---

// The button at the lower screen's top right ("Scn/Scene/ReturnBtn_LZ.bin"), which asks for a scene when pressed.
class ReturnButton : public SpriteButton {
public:
    void MountArchive();
    void Init(int sceneId, int plane, int resource);
    void Update();
    void Draw();
    void UnmountArchive();

    /* 0x0F4 */ int mSceneId;  // Asked for when pressed, -1 for none
    /* 0x0F8 */ BOOL mHeld;    // It is being touched
    /* 0x0FC */ BOOL mPressed;
}; // 0x100

// --- The Mii news screen ---

// The background of the lower screen of the Mii news ("Scn/Scene/SceneMiiNews_LZ.bin": a TV frame) and its button.
class NewsButton : public SpriteButton {
public:
    static void LoadBackground();
    void Init(int resource);
    void Update(Scene *scene, BOOL leave);
    void Draw();
    static void Unload();

    /* 0x0F4 */ BOOL mPressed;
}; // 0xF8

#endif // SCENE_SCENEHELPERS_H
