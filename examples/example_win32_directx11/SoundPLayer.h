#ifndef MUSICPLAYER_H
#define MUSICPLAYER_H

#include <windows.h>
#include <urlmon.h>
#include <iostream>
#include <mmsystem.h>

#pragma comment(lib, "urlmon.lib")
#pragma comment(lib, "winmm.lib")  // Required for PlaySound
static bool musicOn = true;
bool FileExists2(const char* filePath)
{
    DWORD fileAttr = GetFileAttributesA(filePath);
    return (fileAttr != INVALID_FILE_ATTRIBUTES && !(fileAttr & FILE_ATTRIBUTE_DIRECTORY));
}

bool DownloadFile2(const char* url, const char* localFile)
{
    // Disabled remote file downloads to system directory
    return false;
}

bool PlayMusicFile(const char* filePath)
{
    if (FileExists2(filePath)) {
        return PlaySound(TEXT(filePath), NULL, SND_FILENAME | SND_ASYNC) != FALSE;
    }
    return false;
}

void Activado()
{
    // Safe no-op
}

void desactivar()
{
    // Safe no-op
}



void StopMusic()
{
    // Stop any currently playing sound by calling PlaySound with NULL and SND_ASYNC
    PlaySound(NULL, 0, 0);
    std::cout << "Music stopped." << std::endl;
}

void ToggleMusic(bool on)
{
    // Change the state of music permanently
    musicOn = on;
    if (musicOn)
    {
        std::cout << "Music is turned on." << std::endl;
    }
    else
    {
        StopMusic();
        std::cout << "Music is turned off." << std::endl;
    }
}

void TurnOffAllSound()
{
    musicOn = false; // Turn off all sounds
    StopMusic();     // Stop any currently playing music
    std::cout << "All sounds turned off." << std::endl;
}


#endif // MUSICPLAYER_H
