#ifndef SONG_SONG_H
#define SONG_SONG_H

#include <nitro.h>

// A song as the saved game keeps it (0x40 bytes, GameData_GetSong copies one out of the saved game, GameData_SetSong in),
// with the number it is kept under. Overlays 92 and 109 use it.
//
// The names are descriptive, not the original: no name of this class survives in the ROM.

// The parts of a slot's table (gSongSlotTables: 0xE0 bytes a slot, eight parts of 0x1C)
struct SongPart {
    /* 0x00 */ u8 mUnknown00[4];
    /* 0x04 */ u8 mLength;
    /* 0x05 */ u8 mWordGroups[7];
    /* 0x0C */ u32 mWords[4];
}; // 0x1C

struct SongSlotTable {
    SongPart mParts[8];
}; // 0xE0

// One of the song's 21 notes (u16 at 0x16 on)
struct SongNote {
    u16 mKind : 3;   // 1 to 4 for the notes SetNotesFromSlot changes
    u16 mValue : 9;
    u16 mRest : 4;
};

class SongEntry {
public:
    SongEntry();
    void Save(u8 song);
    void Load(u8 song);
    void Clear();
    BOOL SetNotesFromSlot(int value, int slot);
    void FindPart(int slot, int index, int *part, int *offset);

    /* 0x00 */ ATTRIBUTE_ALIGN(4) wchar_t mTitle[11];
    /* 0x16 */ SongNote mNotes[21];
    /* 0x40 */ u8 mSong; // The number it is kept under in the saved game, 0xFF for none
}; // 0x44

#endif // SONG_SONG_H
