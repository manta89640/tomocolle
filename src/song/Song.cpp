#include <nitro.h>

#include "GameData.h"
#include "song/Song.h"

extern "C" {
extern const u16 gFallbackSongWordValues[];
extern const SongSlotTable gSongSlotTables[];
void GameData_GetSong(GameData *game, u8 song, SongEntry *entry);
void GameData_SetSong(GameData *game, u8 song, SongEntry *entry);
}

SongEntry::SongEntry() {
    Clear();
}

void SongEntry::Save(u8 song) {
    GameData_SetSong(&gGameData, song, this);
}

void SongEntry::Load(u8 song) {
    GameData_GetSong(&gGameData, song, this);
}

void SongEntry::Clear() {
    mSong = 0xFF;
    MI_CpuFill8(this, 0, 0x40);
}

BOOL SongEntry::SetNotesFromSlot(int value, int slot) {
    BOOL changed = FALSE;
    for (int i = 0; i < 21; i++) {
        SongNote *note = &mNotes[i];
        if ((u32)(note->mKind - 1) <= 3 && (note->mValue == value || value == -1)) {
            int part;
            int offset;
            FindPart(slot, i, &part, &offset);
            u16 newValue = gFallbackSongWordValues[gSongSlotTables[slot].mParts[part].mWordGroups[offset]];
            note->mKind = 0;
            note->mValue = newValue;
            changed = TRUE;
        }
    }
    return changed;
}

void SongEntry::FindPart(int slot, int index, int *part, int *offset) {
    int total = 0;
    for (int i = 0; i < 8; i++) {
        total += gSongSlotTables[slot].mParts[i].mLength;
    }
    if (index >= total) {
        *part = -1;
        *offset = -1;
        return;
    }
    for (int i = 0; i < 8; i++) {
        int rest = index - gSongSlotTables[slot].mParts[i].mLength;
        if (rest >= 0) {
            index = rest;
        } else {
            *part = i;
            break;
        }
    }
    *offset = index;
}
