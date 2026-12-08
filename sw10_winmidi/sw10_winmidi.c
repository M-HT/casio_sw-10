/**
 *
 *  Copyright (C) 2022-2026 Roman Pauer
 *
 *  Permission is hereby granted, free of charge, to any person obtaining a copy of
 *  this software and associated documentation files (the "Software"), to deal in
 *  the Software without restriction, including without limitation the rights to
 *  use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 *  of the Software, and to permit persons to whom the Software is furnished to do
 *  so, subject to the following conditions:
 *
 *  The above copyright notice and this permission notice shall be included in all
 *  copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *  SOFTWARE.
 *
 */

#if defined(UNICODE) && !defined(_UNICODE)
    #define _UNICODE UNICODE
#elif defined(_UNICODE) && !defined(UNICODE)
    #define UNICODE _UNICODE
#endif

#include <windows.h>
#include <tchar.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <process.h>
#include <conio.h>
#include <dsound.h>
#include "windows-wasapi.h"
#include "VLSG.h"

#if defined(__GNUC__)
    #define INLINE __inline__
    #define NOINLINE __attribute__ ((__noinline__))
#elif defined(_MSC_VER)
    #define INLINE __inline
    #if (_MSC_VER >= 1300)
        #define NOINLINE __declspec(noinline)
    #else
        #define NOINLINE
    #endif
#else
    #define INLINE inline
    #define NOINLINE
#endif

#if !defined(LOAD_LIBRARY_SEARCH_SYSTEM32)
    #define LOAD_LIBRARY_SEARCH_SYSTEM32 0x800
#endif

#if !defined(HWND_MESSAGE)
    #define HWND_MESSAGE ((HWND)(-3))
#endif

#ifdef __cplusplus
#define REF(x) x
#else
#define REF(x) &(x)
#endif



#define ROMSIZE (2 * 1024 * 1024)

#define SYSEX_BUFFER_SIZE 512
#define NUM_SYSEX_BUFFERS 128

#define WM_TRAYICON (WM_USER + 1)
#define IDM_QUIT 1


// Multimedia Class Scheduler Service Functions
typedef HANDLE (WINAPI *AvSetMmThreadCharacteristicsWFunc) (LPCWSTR TaskName, LPDWORD TaskIndex);
typedef BOOL (WINAPI *AvRevertMmThreadCharacteristicsFunc) (HANDLE AvrtHandle);

typedef HRESULT (WINAPI *DirectSoundCreateFunc)(LPGUID lpGuid, LPDIRECTSOUND* ppDS, LPUNKNOWN pUnkOuter);


static HMIDIIN hMidiIn;
static HANDLE hThread;
static HWAVEOUT hWaveOut;
static unsigned int midi_sysex_index;
static volatile int midi_closing, midi_event_written, quit_program;
static uint8_t running_status;
static CRITICAL_SECTION midi_sysex_critsec;
static uint8_t midi_sysex_buffer[NUM_SYSEX_BUFFERS * SYSEX_BUFFER_SIZE];
static MIDIHDR midi_sysex_header[NUM_SYSEX_BUFFERS];

static HMODULE hAvrt;
static AvSetMmThreadCharacteristicsWFunc dyn_AvSetMmThreadCharacteristicsW;
static AvRevertMmThreadCharacteristicsFunc dyn_AvRevertMmThreadCharacteristics;

static int frequency, polyphony, reverb_effect, enhanced_mode, run_in_tray;
static const _TCHAR *rom_filepath = _T("ROMSXGM.BIN");
static const _TCHAR *midi_port_name = NULL;

static uint8_t *rom_address;
static uint32_t outbuf_counter;
static volatile uint32_t freebuf_index;
static unsigned int bytes_per_call, samples_per_call;
static uint8_t midi_buffer[65536];
static uint8_t *midi_buf[16];
static WAVEHDR wave_header[16];

static int output_type;

static HMODULE hDSound;
static DirectSoundCreateFunc dyn_DirectSoundCreate;
static LPDIRECTSOUND pDirectSound;
static LPDIRECTSOUNDBUFFER pDirectSoundPrimary, pDirectSoundBuffer;

static IAudioClient *wasapi_client;
static IAudioRenderClient *wasapi_render;

static DWORD start_time;

static NOTIFYICONDATA notify_icon_data;
static HANDLE hWindowThread;

#define ICON_DWORD(a,b,c,d) ( ((DWORD)(a)) | (((DWORD)(b)) << 8) | (((DWORD)(c)) << 16) | (((DWORD)(d)) << 24) )
static const DWORD icon_pixel_data[2*32] =
{
    // AND mask
    ICON_DWORD(0x00,0x00,0x00,0x00), // 0
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00), // 8
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00), // 16
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00), // 24
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),

    // XOR mask
    ICON_DWORD(0xff,0xff,0xff,0xff), // 0
    ICON_DWORD(0xff,0xff,0xff,0xff),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x0f,0x03,0xc0,0xf0),
    ICON_DWORD(0x1f,0x87,0xe1,0xf8),
    ICON_DWORD(0x39,0xcc,0x33,0x0c),
    ICON_DWORD(0x30,0xcc,0x33,0x80),
    ICON_DWORD(0x30,0x0f,0xf1,0xf0), // 8
    ICON_DWORD(0x30,0x0f,0xf0,0xf8),
    ICON_DWORD(0x30,0xcc,0x30,0x1c),
    ICON_DWORD(0x39,0xcc,0x33,0x0c),
    ICON_DWORD(0x1f,0x8c,0x31,0xf8),
    ICON_DWORD(0x0f,0x0c,0x30,0xf0),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0xff,0xff,0xff,0xff), // 16
    ICON_DWORD(0xff,0xff,0xff,0xff),
    ICON_DWORD(0xc0,0x1c,0xc0,0x73),
    ICON_DWORD(0xc0,0x0c,0xc0,0x33),
    ICON_DWORD(0xcc,0xcc,0xff,0x33),
    ICON_DWORD(0xcc,0xcc,0xff,0x33),
    ICON_DWORD(0xcc,0xcc,0xcf,0x33),
    ICON_DWORD(0xcc,0xcc,0xcf,0x33),
    ICON_DWORD(0xcc,0xcc,0xcf,0x33), // 24
    ICON_DWORD(0xcc,0xcc,0xcf,0x33),
    ICON_DWORD(0xcc,0xcc,0xc0,0x33),
    ICON_DWORD(0xcc,0xcc,0xc0,0x73),
    ICON_DWORD(0xff,0xff,0xff,0xff),
    ICON_DWORD(0xff,0xff,0xff,0xff),
    ICON_DWORD(0x00,0x00,0x00,0x00),
    ICON_DWORD(0x00,0x00,0x00,0x00),
};


static uint32_t VLSG_GetTime(void)
{
    return timeGetTime() - start_time;
}


static INLINE void WRITE_LE_UINT32(uint8_t *ptr, uint32_t value)
{
    ptr[0] = value & 0xff;
    ptr[1] = (value >> 8) & 0xff;
    ptr[2] = (value >> 16) & 0xff;
    ptr[3] = (value >> 24) & 0xff;
}

static void write_event(const uint8_t *event, uint32_t length, uint32_t timestamp)
{
    uint8_t event_time[4];

    WRITE_LE_UINT32(event_time, timestamp);

    for (; length != 0; length--,event++)
    {
        VLSG_AddMidiData(event_time, 4);
        VLSG_AddMidiData(event, 1);
    }

    midi_event_written = 1;
}

static void process_event(const uint8_t *data, uint32_t length, uint32_t timestamp)
{
    uint8_t data2[4];

    switch (data[0] >> 4)
    {
        case 0x09:
            if (data[0] != running_status)
            {
                running_status = data[0];
                write_event(data, 3, timestamp);
            }
            else
            {
                write_event(data + 1, 2, timestamp);
            }

#ifdef PRINT_EVENTS
            _tprintf(_T("Note ON, channel:%d note:%d velocity:%d\n"), data[0] & 0x0f, data[1], data[2]);
#endif

            break;

        case 0x08:
            // send note off event as note on with zero velocity to increase the chance of using running status
            data2[0] = data[0] | 0x10;
            data2[1] = data[1];
            data2[2] = 0;

            if (data2[0] != running_status)
            {
                running_status = data2[0];
                write_event(data2, 3, timestamp);
            }
            else
            {
                write_event(data2 + 1, 2, timestamp);
            }

#ifdef PRINT_EVENTS
            _tprintf(_T("Note OFF, channel:%d note:%d velocity:%d\n"), data[0] & 0x0f, data[1], data[2]);
#endif

            break;

        case 0x0a:
            // Not used by CASIO SW-10
#if 0
            if (data[0] != running_status)
            {
                running_status = data[0];
                write_event(data, 3, timestamp);
            }
            else
            {
                write_event(data + 1, 2, timestamp);
            }
#endif

#ifdef PRINT_EVENTS
            _tprintf(_T("Keypress, channel:%d note:%d velocity:%d\n"), data[0] & 0x0f, data[1], data[2]);
#endif

            break;

        case 0x0b:
            if (data[0] != running_status)
            {
                running_status = data[0];
                write_event(data, 3, timestamp);
            }
            else
            {
                write_event(data + 1, 2, timestamp);
            }

#ifdef PRINT_EVENTS
            _tprintf(_T("Controller, channel:%d param:%d value:%d\n"), data[0] & 0x0f, data[1], data[2]);
#endif

            break;

        case 0x0c:
            if (data[0] != running_status)
            {
                running_status = data[0];
                write_event(data, 2, timestamp);
            }
            else
            {
                write_event(data + 1, 1, timestamp);
            }

#ifdef PRINT_EVENTS
            _tprintf(_T("Program change, channel:%d value:%d\n"), data[0] & 0x0f, data[1]);
#endif

            break;

        case 0x0d:
            if (data[0] != running_status)
            {
                running_status = data[0];
                write_event(data, 2, timestamp);
            }
            else
            {
                write_event(data + 1, 1, timestamp);
            }

#ifdef PRINT_EVENTS
            _tprintf(_T("Channel pressure, channel:%d value:%d\n"), data[0] & 0x0f, data[1]);
#endif

            break;

        case 0x0e:
            if (data[0] != running_status)
            {
                running_status = data[0];
                write_event(data, 3, timestamp);
            }
            else
            {
                write_event(data + 1, 3, timestamp);
            }

#ifdef PRINT_EVENTS
            _tprintf(_T("Pitch bend, channel:%d value:%d\n"), data[0] & 0x0f, (data[1] | (data[2] << 7)) - 0x2000);
#endif

            break;

        case 0x0f:
            switch (data[0] & 0x0f)
            {
                case 0x00:
                case 0x07:
                    running_status = 0;
                    write_event(data, length, timestamp);

#ifdef PRINT_EVENTS
                    _tprintf(_T("SysEx (fragment) of size %d\n"), length);
#endif

                    break;

                case 0x01:
                    // Not handled by CASIO SW-10
#if 0
                    running_status = 0;
                    write_event(data, 2, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("MTC Quarter Frame, value:%d\n"), data[1]);
#endif

                    break;

                case 0x02:
                    // Not handled by CASIO SW-10
#if 0
                    running_status = 0;
                    write_event(data, 3, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Song Position, value:%d\n"), (data[1] | (data[2] << 7)) - 0x2000);
#endif

                    break;

                case 0x03:
                    // Not handled by CASIO SW-10
#if 0
                    running_status = 0;
                    write_event(data, 2, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Song Select, value:%d\n"), data[1]);
#endif

                    break;

                case 0x06:
                    // Not handled by CASIO SW-10
#if 0
                    running_status = 0;
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Tune Request\n"));
#endif

                    break;

                case 0x08:
                    // Not used by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Clock\n"));
#endif

                    break;

                case 0x09:
                    // Not used by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Tick\n"));
#endif

                    break;

                case 0x0a:
                    // Not used by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Start\n"));
#endif

                    break;

                case 0x0b:
                    // Not used by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Continue\n"));
#endif

                    break;

                case 0x0c:
                    // Not used by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Stop\n"));
#endif

                    break;

                case 0x0e:
                    // Not used by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Active Sense\n"));
#endif

                    break;

                case 0x0f:
                    // Not handled correctly by CASIO SW-10
#if 0
                    write_event(data, 1, timestamp);
#endif

#ifdef PRINT_EVENTS
                    _tprintf(_T("Reset\n"));
#endif

                    break;

                default:
                    break;
        }

        default:
            if (length > 0)
            {
                running_status = 0;
                write_event(data, length, timestamp);

#ifdef PRINT_EVENTS
                _tprintf(_T("SysEx (fragment) of size %d\n"), length);
#endif
            }

            break;
    }
}

static void CALLBACK midi_in_callback(HMIDIIN hMidiIn, UINT wMsg, SIZE_T dwInstance, SIZE_T dwParam1, SIZE_T dwParam2)
{
    MIDIHDR *header;
    uint8_t data[4];

    switch (wMsg)
    {
        case MIM_OPEN:
            _tprintf(_T("Device opened\n"));
            break;

        case MIM_CLOSE:
            _tprintf(_T("Device closed\n"));
            break;

        case MIM_DATA:
        case MIM_MOREDATA:
            data[0] = (uint8_t)dwParam1;
            data[1] = (uint8_t)(dwParam1 >> 8);
            data[2] = (uint8_t)(dwParam1 >> 16);
            process_event(data, 0, (uint32_t)dwParam2);
            break;

        case MIM_LONGDATA:
        case MIM_LONGERROR:
            header = (MIDIHDR *)dwParam1;
            if (header->dwBytesRecorded > 0)
            {
                process_event((uint8_t *)header->lpData, header->dwBytesRecorded, (uint32_t)dwParam2);
            }

            EnterCriticalSection(&midi_sysex_critsec);
            header->dwUser = 1;
            LeaveCriticalSection(&midi_sysex_critsec);

            break;

        case MIM_ERROR:
            running_status = 0;
            break;

        default:
            break;
    }
}

static void CALLBACK wave_out_callback(HWAVEOUT hWaveOut, UINT uMsg, SIZE_T dwInstance, SIZE_T dwParam1, SIZE_T dwParam2)
{
    if (uMsg == WOM_DONE)
    {
        freebuf_index = (freebuf_index + 1) & 15;
    }
}

static DWORD WINAPI midi_sysex_thread(LPVOID lpParameter)
{
    HANDLE hAvrtHandle;
    DWORD dwTaskIndex;

    hAvrtHandle = NULL;
    dwTaskIndex = 0;
    if (hAvrt != NULL)
    {
        hAvrtHandle = dyn_AvSetMmThreadCharacteristicsW(L"Pro Audio", &dwTaskIndex);
    }
    if (hAvrtHandle == NULL)
    {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    }

    while (!midi_closing)
    {
        EnterCriticalSection(&midi_sysex_critsec);
        while ((midi_sysex_header[midi_sysex_index].dwFlags & MHDR_DONE) && (midi_sysex_header[midi_sysex_index].dwUser))
        {
            if (MMSYSERR_NOERROR != midiInUnprepareHeader(hMidiIn, &(midi_sysex_header[midi_sysex_index]), sizeof(MIDIHDR)))
            {
                break;
            }

            midi_sysex_header[midi_sysex_index].dwBytesRecorded = 0;
            midi_sysex_header[midi_sysex_index].dwOffset = 0;
            midi_sysex_header[midi_sysex_index].dwFlags = 0;
            midi_sysex_header[midi_sysex_index].dwUser = 0;

            if (MMSYSERR_NOERROR != midiInPrepareHeader(hMidiIn, &(midi_sysex_header[midi_sysex_index]), sizeof(MIDIHDR)))
            {
                midi_sysex_header[midi_sysex_index].dwFlags |= MHDR_DONE;
                midi_sysex_header[midi_sysex_index].dwUser = 1;
                break;
            }

            if (MMSYSERR_NOERROR != midiInAddBuffer(hMidiIn, &(midi_sysex_header[midi_sysex_index]), sizeof(MIDIHDR)))
            {
                midi_sysex_header[midi_sysex_index].dwFlags |= MHDR_DONE;
                midi_sysex_header[midi_sysex_index].dwUser = 1;
                break;
            }

            midi_sysex_index++;
            if (midi_sysex_index >= NUM_SYSEX_BUFFERS) midi_sysex_index = 0;
        }
        LeaveCriticalSection(&midi_sysex_critsec);

        Sleep(10);
    }

    if (hAvrtHandle != NULL)
    {
        dyn_AvRevertMmThreadCharacteristics(hAvrtHandle);
    }

    return 0;
}

static void list_ports(void)
{
    UINT num_devices, devid;
    MIDIINCAPS midicaps;

    num_devices = midiInGetNumDevs();
    if (num_devices == 0)
    {
        _tprintf(_T("No MIDI input ports found\n"));
    }
    else
    {
        _tprintf(_T("MIDI input ports:\n"));

        for (devid = 0; devid < num_devices; devid++)
        {
            if (MMSYSERR_NOERROR != midiInGetDevCaps(devid, &midicaps, sizeof(midicaps))) continue;

            _tprintf(_T("%u: %s\n"), devid, midicaps.szPname);
        }
    }

    exit(1);
}

static void usage(const _TCHAR *progname)
{
    static const _TCHAR basename[] = _T("sw10_winmidi");

    if (progname == NULL)
    {
        progname = basename;
    }
    else
    {
        const _TCHAR *slash;

        slash = _tcsrchr(progname, _T('/'));
        if (slash != NULL)
        {
            progname = slash + 1;
        }
    }

    _tprintf(
        _T("%s - CASIO Software Sound Generator SW-10\n")
        _T("Usage: %s [OPTIONS]...\n")
        _T("  -i NAME  MIDI input port (name or number)\n")
        _T("  -o NUM   Output type (0=autodetect [default], 1=WaveOut, 2=DirectSound, 3=WASAPI)\n")
        _T("  -f NUM   Frequency (0 = 11025 Hz, 1 = 22050 Hz, 2 = 44100 Hz [default])\n")
        _T("  -p NUM   Polyphony (0 = 24 voices, 1 = 32 voices, 2 = 48 voices, 3 = 64 voices [default])\n")
        _T("  -e NUM   Reverb effect (0 = off [default], 1 = reverb 1, 2 = reverb 2)\n")
        _T("  -r PATH  Rom path (path to ROMSXGM.BIN)\n")
        _T("  -m NUM   Mode (0 = original, 1 = enhanced [default])\n")
        _T("  -d       Run in system tray\n")
        _T("  -s       List MIDI input ports\n")
        _T("  -h       Help\n"),
        basename,
        progname
    );
    exit(1);
}

NOINLINE static void read_arguments(int argc, _TCHAR *argv[]);
static void read_arguments(int argc, _TCHAR *argv[])
{
    int i, j;

    // frequency: 0 = 11025 Hz, 1 = 22050 Hz, 2 = 44100 Hz
    frequency = 2;

    // polyphony: 0 = 24 voices, 1 = 32 voices, 2 = 48 voices, 3 = 64 voices
    polyphony = 3;

    // reverb effect: 0 = off, 1 = reverb 1, 2 = reverb 2
    reverb_effect = 0;

    // mode: 0 = original, 1 = enhanced
    enhanced_mode = 1;

    run_in_tray = 0;
    output_type = -1;

    for (i = 1; i < argc; i++)
    {
        if (argv[i][0] == _T('-') && argv[i][1] != 0 && argv[i][2] == 0)
        {
            switch (argv[i][1])
            {
                case _T('i'): // midi port name
                    if ((i + 1) < argc)
                    {
                        i++;
                        midi_port_name = argv[i];
                    }
                    break;
                case _T('o'): // output type
                    if ((i + 1) < argc)
                    {
                        i++;
                        j = _ttoi(argv[i]);
                        if (j >= 0 && j <= 3)
                        {
                            output_type = j - 1;
                        }
                    }
                    break;
                case _T('r'): // rom
                    if ((i + 1) < argc)
                    {
                        i++;
                        rom_filepath = argv[i];
                    }
                    break;
                case _T('f'): // frequency
                    if ((i + 1) < argc)
                    {
                        i++;
                        j = _ttoi(argv[i]);
                        if (j >= 0 && j <= 2)
                        {
                            frequency = j;
                        }
                    }
                    break;
                case _T('p'): // polyphony
                    if ((i + 1) < argc)
                    {
                        i++;
                        j = _ttoi(argv[i]);
                        if (j >= 0 && j <= 3)
                        {
                            polyphony = j;
                        }
                    }
                    break;
                case _T('e'): // reverb effect
                    if ((i + 1) < argc)
                    {
                        i++;
                        j = _ttoi(argv[i]);
                        if (j >= 0 && j <= 2)
                        {
                            reverb_effect = j;
                        }
                    }
                    break;
                case _T('m'): // mode
                    if ((i + 1) < argc)
                    {
                        i++;
                        j = _ttoi(argv[i]);
                        if (j >= 0 && j <= 1)
                        {
                            enhanced_mode = j;
                        }
                    }
                    break;
                case _T('d'): // run in system tray
                    run_in_tray = 1;
                    break;
                case _T('s'): // list midi ports
                    list_ports();
                case _T('h'): // help
                    usage(argv[0]);
                default:
                    break;
            }
        }
        else if (_tcscmp(argv[i], _T("--help")) == 0)
        {
            usage(argv[0]);
        }
    }

    if (midi_port_name == NULL)
    {
        _tprintf(_T("MIDI input port not specified\n\n"));
        list_ports();
    }
}


static void load_windows_dlls(void)
{
    hAvrt = LoadLibraryEx(_T("avrt.dll"), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hAvrt != NULL)
    {
        dyn_AvSetMmThreadCharacteristicsW = (AvSetMmThreadCharacteristicsWFunc)GetProcAddress(hAvrt, "AvSetMmThreadCharacteristicsW");
        dyn_AvRevertMmThreadCharacteristics = (AvRevertMmThreadCharacteristicsFunc)GetProcAddress(hAvrt, "AvRevertMmThreadCharacteristics");
        if ((dyn_AvSetMmThreadCharacteristicsW == NULL) || (dyn_AvRevertMmThreadCharacteristics == NULL))
        {
            FreeLibrary(hAvrt);
            hAvrt = NULL;
        }
    }
}

static int load_rom_file(void)
{
    HANDLE hFile, hMap;
    DWORD dwLow, dwHigh;

    hFile = CreateFile(rom_filepath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return -1;

    dwLow = GetFileSize(hFile, &dwHigh);
    if (dwLow == INVALID_FILE_SIZE)
    {
        if (GetLastError() != NO_ERROR)
        {
            CloseHandle(hFile);
            return -2;
        }
    }

    if (dwHigh == 0 && dwLow < ROMSIZE)
    {
        CloseHandle(hFile);
        return -3;
    }

    hMap = CreateFileMapping(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
    if (hMap == INVALID_HANDLE_VALUE)
    {
        CloseHandle(hFile);
        return -4;
    }

    rom_address = (uint8_t *)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, ROMSIZE);
    if (rom_address == NULL)
    {
        CloseHandle(hMap);
        CloseHandle(hFile);
        return -5;
    }

    CloseHandle(hMap);
    CloseHandle(hFile);

    return 0;
}


NOINLINE static int start_synth(void);
static int start_synth(void)
{
    int i;

    load_windows_dlls();

    if (load_rom_file() < 0)
    {
        _ftprintf(stderr, _T("Error opening ROM file: %s\n"), rom_filepath);
        return -1;
    }

    // set mode
    VLSG_SetEnhancedMode(enhanced_mode);

    // set frequency
    VLSG_SetParameter(PARAMETER_Frequency, frequency);

    // set polyphony
    VLSG_SetParameter(PARAMETER_Polyphony, 0x10 + polyphony);

    // set reverb effect
    VLSG_SetParameter(PARAMETER_Effect, 0x20 + reverb_effect);

    // set address of ROM file
    VLSG_SetParameter(PARAMETER_ROMAddress, (uintptr_t)rom_address);

    // set output buffer
    outbuf_counter = 0;
    memset(midi_buffer, 0, 65536);
    VLSG_SetParameter(PARAMETER_OutputBuffer, (uintptr_t)midi_buffer);

    // split output buffer to 16 subbuffers
    samples_per_call = 256 << frequency;
    bytes_per_call = 4 * samples_per_call;

    for (i = 0; i < 16; i++)
    {
        midi_buf[i] = &(midi_buffer[i * bytes_per_call]);
    }

    // set function GetTime
    VLSG_SetFunc_GetTime(&VLSG_GetTime);

    // start playback
    VLSG_PlaybackStart();

    return 0;
}

static void stop_synth(void)
{
    VLSG_PlaybackStop();
    UnmapViewOfFile(rom_address);
}

static void close_midi_port(void)
{
    int index;

    midi_closing = 1;
    WaitForSingleObject(hThread, INFINITE);
    CloseHandle(hThread);

    midiInStop(hMidiIn);
    midiInReset(hMidiIn);
    for (index = 0; index < NUM_SYSEX_BUFFERS; index++)
    {
        midiInUnprepareHeader(hMidiIn, &(midi_sysex_header[index]), sizeof(MIDIHDR));
    }
    midiInClose(hMidiIn);

    DeleteCriticalSection(&midi_sysex_critsec);
}

NOINLINE static int open_midi_port(void);
static int open_midi_port(void)
{
    UINT num_devices, devid;
    MIDIINCAPS midicaps;
    long device_num;
    int index;
    TCHAR *endptr;
    MMRESULT result;
    TCHAR text[256];
    DWORD threadId;

    num_devices = midiInGetNumDevs();

    errno = 0;
    device_num = _tcstol(midi_port_name, &endptr, 10);
    if ((errno == 0) && (*endptr == 0) && (device_num >= 0) && ((unsigned long)device_num < num_devices))
    {
        devid = (UINT)device_num;
        if (MMSYSERR_NOERROR == midiInGetDevCaps(devid, &midicaps, sizeof(midicaps)))
        {
            _tprintf(_T("MIDI input port: %s\n"), midicaps.szPname);
        }
    }
    else
    {
        for (devid = 0; devid < num_devices; devid++)
        {
            if (MMSYSERR_NOERROR != midiInGetDevCaps(devid, &midicaps, sizeof(midicaps))) continue;

            if (_tcscmp(midicaps.szPname, midi_port_name) == 0)
            {
                _tprintf(_T("MIDI input port: %s\n"), midicaps.szPname);
                break;
            }
        }

        if (devid >= num_devices)
        {
            _ftprintf(stderr, _T("MIDI input port not found\n"));
            return -1;
        }
    }


    hMidiIn = NULL;
    result = midiInOpen(&hMidiIn, devid, (SIZE_T)midi_in_callback, 0, CALLBACK_FUNCTION);
    if (result != MMSYSERR_NOERROR)
    {
        midiInGetErrorText(result, text, 256);
        _ftprintf(stderr, _T("Error opening MIDI input port: %i\n%s\n"), result, text);
        return -2;
    }

    // prepare buffers for sysex messages
    memset(midi_sysex_header, 0, NUM_SYSEX_BUFFERS * sizeof(MIDIHDR));
    for (index = 0; index < NUM_SYSEX_BUFFERS; index++)
    {
        midi_sysex_header[index].lpData = (LPSTR)(midi_sysex_buffer + index * SYSEX_BUFFER_SIZE);
        midi_sysex_header[index].dwBufferLength = SYSEX_BUFFER_SIZE;

        result = midiInPrepareHeader(hMidiIn, &(midi_sysex_header[index]), sizeof(MIDIHDR));
        if (result != MMSYSERR_NOERROR)
        {
            midiInGetErrorText(result, text, 256);
            _ftprintf(stderr, _T("Error preparing midi header: %i\n%s\n"), result, text);
            midiInReset(hMidiIn);
            for (index--; index >= 0; index--)
            {
                midiInUnprepareHeader(hMidiIn, &(midi_sysex_header[index]), sizeof(MIDIHDR));
            }
            midiInClose(hMidiIn);
            return -3;
        }

        result = midiInAddBuffer(hMidiIn, &(midi_sysex_header[index]), sizeof(MIDIHDR));
        if (result != MMSYSERR_NOERROR)
        {
            midiInGetErrorText(result, text, 256);
            _ftprintf(stderr, _T("Error adding midi header: %i\n%s\n"), result, text);
            midiInReset(hMidiIn);
            for (; index >= 0; index--)
            {
                midiInUnprepareHeader(hMidiIn, &(midi_sysex_header[index]), sizeof(MIDIHDR));
            }
            midiInClose(hMidiIn);
            return -4;
        }
    }

    InitializeCriticalSection(&midi_sysex_critsec);

    midi_sysex_index = 0;
    midi_closing = 0;
    midi_event_written = 0;
    quit_program = 0;
    running_status = 0;

    hThread = CreateThread(NULL, 65536, &midi_sysex_thread, NULL, 0, &threadId);
    if (hThread == NULL)
    {
        _ftprintf(stderr, _T("Error creating thread: %i\n"), (int)GetLastError());
        midiInReset(hMidiIn);
        for (index = 0; index < NUM_SYSEX_BUFFERS; index++)
        {
            midiInUnprepareHeader(hMidiIn, &(midi_sysex_header[index]), sizeof(MIDIHDR));
        }
        midiInClose(hMidiIn);
        DeleteCriticalSection(&midi_sysex_critsec);
        return -5;
    }

    start_time = timeGetTime();
    result = midiInStart(hMidiIn);
    if (result != MMSYSERR_NOERROR)
    {
        midiInGetErrorText(result, text, 256);
        _ftprintf(stderr, _T("Error starting MIDI input port: %i\n%s\n"), result, text);
        close_midi_port();
        return -6;
    }

    return 0;
}


static int open_pcm_output_wasapi(WAVEFORMATEX *wfx)
{
    int retval;
    HRESULT hr;
    IMMDeviceEnumerator *enumerator;
    IMMDevice *device;

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr))
    {
        if (output_type >= 0)
        {
            _ftprintf(stderr, _T("Error initializing COM library: %li\n"), hr);
        }
        return -1;
    }

    hr = CoCreateInstance(REF(CLSID_MMDeviceEnumerator), NULL, CLSCTX_ALL, REF(IID_IMMDeviceEnumerator), (void **)&enumerator);
    if (FAILED(hr))
    {
        if (output_type >= 0)
        {
            _ftprintf(stderr, _T("Error creating WASAPI object: %li\n"), hr);
        }
        retval = -2;
        goto error1;
    }

    hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(enumerator, eRender, eMultimedia, &device);
    IMMDeviceEnumerator_Release(enumerator);
    if (FAILED(hr))
    {
        _ftprintf(stderr, _T("Error getting default audio point: %li\n"), hr);
        retval = -3;
        goto error1;
    }

    hr = IMMDevice_Activate(device, REF(IID_IAudioClient), CLSCTX_ALL, NULL, (void **)&wasapi_client);
    IMMDevice_Release(device);
    if (FAILED(hr))
    {
        _ftprintf(stderr, _T("Error activating audio device: %li\n"), hr);
        retval = -4;
        goto error1;
    }

    hr = IAudioClient_Initialize(
        wasapi_client,
        AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
        (((16 * samples_per_call) * (uint64_t)10000000u) + (wfx->nSamplesPerSec - 1)) / wfx->nSamplesPerSec,
        0,
        wfx,
        NULL
    );
    if (FAILED(hr))
    {
        _ftprintf(stderr, _T("Error initializing audio client: %li\n"), hr);
        retval = -5;
        goto error2;
    }

    hr = IAudioClient_GetService(wasapi_client, REF(IID_IAudioRenderClient), (void **)&wasapi_render);
    if (FAILED(hr))
    {
        _ftprintf(stderr, _T("Error getting audio render client: %li\n"), hr);
        retval = -6;
        goto error2;
    }

    return 0;

error2:
    IAudioClient_Release(wasapi_client);
error1:
    CoUninitialize();
    return retval;
}

static int open_pcm_output_dsound(WAVEFORMATEX *wfx)
{
    int retval;
    HRESULT result;
    DSBUFFERDESC desc;

    hDSound = LoadLibraryEx(_T("dsound.dll"), NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hDSound == NULL)
    {
        if (output_type >= 0)
        {
            _ftprintf(stderr, _T("Error loading DirectSound library\n"));
        }
        return -1;
    }

    dyn_DirectSoundCreate = (DirectSoundCreateFunc)GetProcAddress(hDSound, "DirectSoundCreate");
    if (dyn_DirectSoundCreate == NULL)
    {
        if (output_type >= 0)
        {
            _ftprintf(stderr, _T("Error loading DirectSound library\n"));
        }
        retval = -2;
        goto error1;
    }

    result = dyn_DirectSoundCreate(NULL, &pDirectSound, NULL);
    if (result != DS_OK)
    {
        _ftprintf(stderr, _T("Error creating DirectSound object: %li\n"), result);
        retval = -3;
        goto error1;
    }

    result = IDirectSound_SetCooperativeLevel(pDirectSound, GetDesktopWindow(), DSSCL_PRIORITY);
    if (result != DS_OK)
    {
        _ftprintf(stderr, _T("Error setting DirectSound cooperative level: %li\n"), result);
        retval = -4;
        goto error2;
    }

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
    result = IDirectSound_CreateSoundBuffer(pDirectSound, &desc, &pDirectSoundPrimary, NULL);
    if (result != DS_OK)
    {
        _ftprintf(stderr, _T("Error creating DirectSound primary buffer: %li\n"), result);
        retval = -5;
        goto error2;
    }

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_STICKYFOCUS | DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2;
    desc.dwBufferBytes = 16 * bytes_per_call;
    desc.lpwfxFormat = wfx;
    result = IDirectSound_CreateSoundBuffer(pDirectSound, &desc, &pDirectSoundBuffer, NULL);
    if (result != DS_OK)
    {
        _ftprintf(stderr, _T("Error creating DirectSound buffer: %li\n"), result);
        retval = -6;
        goto error3;
    }

    result = IDirectSoundBuffer_SetFormat(pDirectSoundPrimary, wfx);
    if (result != DS_OK)
    {
        _ftprintf(stderr, _T("Error setting DirectSoundBuffer format: %li\n"), result);
        retval = -7;
        goto error4;
    }

    return 0;

error4:
    IDirectSoundBuffer_Release(pDirectSoundBuffer);
error3:
    IDirectSoundBuffer_Release(pDirectSoundPrimary);
error2:
    IDirectSound_Release(pDirectSound);
error1:
    FreeLibrary(hDSound);
    return retval;
}

NOINLINE static int open_pcm_output(void);
static int open_pcm_output(void)
{
    WAVEFORMATEX wfx;
    MMRESULT result;
    int index;
    TCHAR text[256];

    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 2;
    wfx.nSamplesPerSec = 11025 << frequency;
    wfx.nAvgBytesPerSec = 44100 << frequency;
    wfx.nBlockAlign = 4;
    wfx.wBitsPerSample = 16;
    wfx.cbSize = 0;

    if (output_type < 0 || output_type == 2)
    {
        if (!open_pcm_output_wasapi(&wfx))
        {
            _tprintf(_T("Output Type: %s\n"), _T("WASAPI"));
            output_type = 2;
            return 0;
        }
        else if (output_type >= 0) return -20;
    }

    if (output_type < 0 || output_type == 1)
    {
        if (!open_pcm_output_dsound(&wfx))
        {
            _tprintf(_T("Output Type: %s\n"), _T("DirectSound"));
            output_type = 1;
            return 0;
        }
        else if (output_type >= 0) return -10;
    }

    hWaveOut = NULL;
    result = waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, (SIZE_T)&wave_out_callback, 0, CALLBACK_FUNCTION);
    if (result != MMSYSERR_NOERROR)
    {
        waveOutGetErrorText(result, text, 256);
        _ftprintf(stderr, _T("Error opening WAVE output: %i\n%s\n"), result, text);
        return -1;
    }

    memset(wave_header, 0, 16 * sizeof(WAVEHDR));
    for (index = 0; index < 16; index++)
    {
        wave_header[index].lpData = (LPSTR)(midi_buf[index]);
        wave_header[index].dwBufferLength = bytes_per_call;

        result = waveOutPrepareHeader(hWaveOut, &(wave_header[index]), sizeof(WAVEHDR));
        if (result != MMSYSERR_NOERROR)
        {
            waveOutGetErrorText(result, text, 256);
            _ftprintf(stderr, _T("Error preparing wave header: %i\n%s\n"), result, text);
            waveOutReset(hWaveOut);
            for (index--; index >= 0; index--)
            {
                waveOutUnprepareHeader(hWaveOut, &(wave_header[index]), sizeof(WAVEHDR));
            }
            waveOutClose(hWaveOut);
            return -2;
        }
    }

    _tprintf(_T("Output Type: %s\n"), _T("WaveOut"));
    output_type = 0;
    return 0;
}

static void close_pcm_output(void)
{
    int index;

    if (output_type == 2)
    {
        IAudioClient_Stop(wasapi_client);
        IAudioRenderClient_Release(wasapi_render);
        IAudioClient_Release(wasapi_client);
    }
    else if (output_type == 1)
    {
        IDirectSoundBuffer_Stop(pDirectSoundBuffer);
        IDirectSoundBuffer_Release(pDirectSoundBuffer);
        IDirectSoundBuffer_Release(pDirectSoundPrimary);
        IDirectSound_Release(pDirectSound);
        FreeLibrary(hDSound);
    }
    else
    {
        waveOutReset(hWaveOut);
        for (index = 0; index < 16; index++)
        {
            waveOutUnprepareHeader(hWaveOut, &(wave_header[index]), sizeof(WAVEHDR));
        }
        waveOutClose(hWaveOut);
    }
}


static LRESULT CALLBACK window_procedure(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    POINT pt;
    HMENU menu;

    switch (Msg)
    {
        case WM_TRAYICON:
            if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU)
            {
                menu = CreatePopupMenu();
                AppendMenu(menu, MF_STRING, IDM_QUIT, _T("Quit"));

                GetCursorPos(&pt);
                SetForegroundWindow(hWnd);
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, NULL);
                DestroyMenu(menu);
                PostMessage(hWnd, WM_NULL, 0, 0);
            }
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == IDM_QUIT && HIWORD(wParam) == 0)
            {
                DestroyWindow(hWnd);
            }
            return 0;

        case WM_DESTROY:
            Shell_NotifyIcon(NIM_DELETE, &notify_icon_data);
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProc(hWnd, Msg, wParam, lParam);
    }
}

static unsigned __stdcall window_thread(void *arglist)
{
    static const _TCHAR trayname[] = _T("CASIO Software Sound Generator SW-10");

    HINSTANCE hInst;
    WNDCLASS window_class;
    HBITMAP hBitmap;
    HICON hIcon;
    ICONINFO icon_info;
    HWND hWnd;
    MSG msg;

    hInst = GetModuleHandle(NULL);

    memset(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = &window_procedure;
    window_class.hInstance = hInst;
    window_class.lpszClassName = trayname;
    RegisterClass(&window_class);

    hBitmap = CreateBitmap(32, 2*32, 1, 1, icon_pixel_data);
    if (hBitmap != NULL)
    {
        icon_info.fIcon = TRUE;
        icon_info.hbmMask = hBitmap;
        icon_info.hbmColor = NULL;

        hIcon = CreateIconIndirect(&icon_info);

        DeleteObject(hBitmap);
    }
    else hIcon = NULL;

    hWnd = CreateWindowEx(0, window_class.lpszClassName, trayname, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, hInst, NULL);

    memset(&notify_icon_data, 0, sizeof(notify_icon_data));
    notify_icon_data.cbSize = sizeof(notify_icon_data);
    notify_icon_data.hWnd = hWnd;
    notify_icon_data.uID = 1;
    notify_icon_data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    notify_icon_data.uCallbackMessage = WM_TRAYICON;
    notify_icon_data.hIcon = hIcon;

#if (defined(_MSC_VER) && __STDC_WANT_SECURE_LIB__) || (defined(__MINGW32__) && defined(_UCRT)) || (defined(__STDC_LIB_EXT1__) && __STDC_WANT_LIB_EXT1__)
    _tcscpy_s(notify_icon_data.szTip, sizeof(notify_icon_data.szTip) / sizeof(notify_icon_data.szTip[0]), trayname);
#else
    _tcscpy(notify_icon_data.szTip, trayname);
#endif

    Shell_NotifyIcon(NIM_ADD, &notify_icon_data);

    while (GetMessage(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    quit_program = 1;

    _endthreadex(0);
    return 0;
}

NOINLINE static void add_to_tray(void);
static void add_to_tray(void)
{
    unsigned threadId;

    FreeConsole();

    hWindowThread = (HANDLE)_beginthreadex(NULL, 0, &window_thread, NULL, 0, &threadId);
}

NOINLINE static void main_loop(void);
static void main_loop(void)
{
    int index, is_paused, has_console;
    DWORD last_written_time, current_time, status, play_cursor, write_cursor, write_position, bytes_available, audio_bytes1, audio_bytes2;
    UINT32 buffer_padding;
    LPVOID audio_ptr1, audio_ptr2;
    HRESULT result;
    HANDLE hAvrtHandle, hInput;
    DWORD dwTaskIndex, mode;

    hAvrtHandle = NULL;
    dwTaskIndex = 0;
    if (hAvrt != NULL)
    {
        hAvrtHandle = dyn_AvSetMmThreadCharacteristicsW(L"Pro Audio", &dwTaskIndex);
    }
    if (hAvrtHandle == NULL)
    {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    }

    has_console = 0;
    hInput = GetStdHandle(STD_INPUT_HANDLE);
    if (hInput != NULL && hInput != INVALID_HANDLE_VALUE && GetConsoleMode(hInput, &mode))
    {
        has_console = 1;
    }

    write_position = 0;
    freebuf_index = 1;

    if (output_type == 2)
    {
        if (SUCCEEDED(IAudioRenderClient_GetBuffer(wasapi_render, 14 * samples_per_call, (BYTE **)&audio_ptr1)))
        {
            memset(audio_ptr1, 0, 14 * bytes_per_call);
            IAudioRenderClient_ReleaseBuffer(wasapi_render, 14 * samples_per_call, 0);
        }
    }
    else if (output_type == 1)
    {
        if (DS_OK == IDirectSoundBuffer_Lock(pDirectSoundBuffer, 0, 14 * bytes_per_call, &audio_ptr1, &audio_bytes1, &audio_ptr2, &audio_bytes2, 0))
        {
            memset(audio_ptr1, 0, audio_bytes1);
            if (audio_bytes2 != 0)
            {
                memset(audio_ptr2, 0, audio_bytes2);
            }
            write_position += audio_bytes1 + audio_bytes2;
            IDirectSoundBuffer_Unlock(pDirectSoundBuffer, audio_ptr1, audio_bytes1, audio_ptr2, audio_bytes2);
        }
    }
    else
    {
        for (index = 2; index < 16; index++)
        {
            waveOutWrite(hWaveOut, &(wave_header[index]), sizeof(WAVEHDR));
        }
    }

    is_paused = 0;
    // pause pcm playback at the beginning
    if (output_type == 2 || output_type == 1)
    {
        is_paused = 1;
    }
    else
    {
        if (MMSYSERR_NOERROR == waveOutPause(hWaveOut))
        {
            is_paused = 1;
        }
    }

    if (is_paused)
    {
        _tprintf(_T("PCM playback paused\n"));
    }
    else
    {
        // if pausing doesn't work then set time of last written event as current time, so the next attempt to pause will be in 60 seconds
        last_written_time = timeGetTime();
    }

    midi_event_written = 0;

    if (has_console)
    {
        _tprintf(_T("Press 'Q' to quit...\n\n"));
    }

    while (!quit_program)
    {
        Sleep(10);

        if (has_console)
        {
            if (_kbhit())
            {
                int ch = _getch();
                if (ch == 'q' || ch == 'Q') break;
            }
        }

        if (midi_event_written)
        {
            midi_event_written = 0;

            // remember time of last written event
            last_written_time = timeGetTime();

            if (is_paused)
            {
                is_paused = 0;
                if (output_type == 2)
                {
                    IAudioClient_Start(wasapi_client);
                }
                else if (output_type == 1)
                {
                    IDirectSoundBuffer_Play(pDirectSoundBuffer, 0, 0, DSBPLAY_LOOPING);
                }
                else
                {
                    waveOutRestart(hWaveOut);
                }
                _tprintf(_T("PCM playback unpaused\n"));
            }
        }
        else
        {
            if (is_paused)
            {
                continue;
            }

            current_time = timeGetTime();
            // if more than 60 seconds elapsed from last written event, then pause pcm playback
            if (current_time - last_written_time > 60000)
            {
                if (output_type == 2)
                {
                    if (SUCCEEDED(IAudioClient_Stop(wasapi_client)))
                    {
                        is_paused = 1;
                    }
                }
                else if (output_type == 1)
                {
                    if (DS_OK == IDirectSoundBuffer_Stop(pDirectSoundBuffer))
                    {
                        is_paused = 1;
                    }
                }
                else
                {
                    if (MMSYSERR_NOERROR == waveOutPause(hWaveOut))
                    {
                        is_paused = 1;
                    }
                }

                if (is_paused)
                {
                    _tprintf(_T("PCM playback paused\n"));
                    continue;
                }
                else
                {
                    // if pausing doesn't work then set time of last written event as current time, so the next attempt to pause will be in 60 seconds
                    last_written_time = current_time;
                }
            }
        }

        if (output_type == 2)
        {
            buffer_padding = 16 * samples_per_call;
            IAudioClient_GetCurrentPadding(wasapi_client, &buffer_padding);

            for (; buffer_padding <= 13 * samples_per_call; buffer_padding += samples_per_call)
            {
                result = IAudioRenderClient_GetBuffer(wasapi_render, samples_per_call, (BYTE **)&audio_ptr1);

                VLSG_FillOutputBuffer(outbuf_counter);

                if (SUCCEEDED(result))
                {
                    memcpy(audio_ptr1, midi_buf[outbuf_counter & 15], bytes_per_call);
                    IAudioRenderClient_ReleaseBuffer(wasapi_render, samples_per_call, 0);
                }

                outbuf_counter++;
            }
        }
        else if (output_type == 1)
        {
            status = 0;
            IDirectSoundBuffer_GetStatus(pDirectSoundBuffer, &status);
            if (status & DSBSTATUS_BUFFERLOST)
            {
                if (DS_OK != IDirectSoundBuffer_Restore(pDirectSoundBuffer))
                {
                    continue;
                }

                if (DS_OK != IDirectSoundBuffer_Play(pDirectSoundBuffer, 0, 0, DSBPLAY_LOOPING))
                {
                    is_paused = 1;
                    continue;
                }
            }

            IDirectSoundBuffer_GetCurrentPosition(pDirectSoundBuffer, &play_cursor, &write_cursor);
            if (write_position <= play_cursor)
            {
                bytes_available = play_cursor - write_position;
            }
            else
            {
                bytes_available = (16 * bytes_per_call) - (write_position - play_cursor);
            }

            for (; bytes_available >= 3 * bytes_per_call; bytes_available -= bytes_per_call)
            {
                result = IDirectSoundBuffer_Lock(pDirectSoundBuffer, write_position, bytes_per_call, &audio_ptr1, &audio_bytes1, &audio_ptr2, &audio_bytes2, 0);

                VLSG_FillOutputBuffer(outbuf_counter);

                if (result == DS_OK)
                {
                    memcpy(audio_ptr1, midi_buf[outbuf_counter & 15], audio_bytes1);
                    if (audio_bytes2 != 0)
                    {
                        memcpy(audio_ptr2, midi_buf[outbuf_counter & 15] + audio_bytes1, audio_bytes2);
                    }
                }

                outbuf_counter++;
                write_position += audio_bytes1 + audio_bytes2;
                if (write_position >= 16 * bytes_per_call)
                {
                    write_position -= 16 * bytes_per_call;
                }

                if (result == DS_OK)
                {
                    IDirectSoundBuffer_Unlock(pDirectSoundBuffer, audio_ptr1, audio_bytes1, audio_ptr2, audio_bytes2);
                }
            }
        }
        else
        {
            while (((outbuf_counter + 1) & 15) != freebuf_index)
            {
                VLSG_FillOutputBuffer(outbuf_counter);

                wave_header[outbuf_counter & 15].dwFlags &= ~(DWORD)WHDR_DONE;
                waveOutWrite(hWaveOut, &(wave_header[outbuf_counter & 15]), sizeof(WAVEHDR));

                outbuf_counter++;
            }
        }
    };

    if (hAvrtHandle != NULL)
    {
        dyn_AvRevertMmThreadCharacteristics(hAvrtHandle);
    }

    if (run_in_tray && hWindowThread != NULL)
    {
        WaitForSingleObject(hWindowThread, INFINITE);
        CloseHandle(hWindowThread);
    }
}

#ifdef __cplusplus
extern "C"
#endif
int _tmain(int argc, _TCHAR *argv[])
{
    read_arguments(argc, argv);

    if (start_synth() < 0)
    {
        return 2;
    }

    if (open_pcm_output() < 0)
    {
        stop_synth();
        return 5;
    }

    if (open_midi_port() < 0)
    {
        close_pcm_output();
        stop_synth();
        return 6;
    }

    if (run_in_tray)
    {
        add_to_tray();
    }

    main_loop();

    close_midi_port();
    close_pcm_output();
    stop_synth();
    return 0;
}

