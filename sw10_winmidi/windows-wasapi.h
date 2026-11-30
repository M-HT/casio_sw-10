/**
 *
 *  Copyright (C) 2026 Roman Pauer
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

#define AUDCLNT_STREAMFLAGS_CROSSPROCESS 0x00010000
#define AUDCLNT_STREAMFLAGS_LOOPBACK 0x00020000
#define AUDCLNT_STREAMFLAGS_EVENTCALLBACK 0x00040000
#define AUDCLNT_STREAMFLAGS_NOPERSIST 0x00080000
#define AUDCLNT_STREAMFLAGS_RATEADJUST 0x00100000
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000


typedef enum _EDataFlow {
    eRender = 0,
    eCapture = 1,
    eAll = 2,
    EDataFlow_enum_count = 3
} EDataFlow;

typedef enum _ERole {
    eConsole = 0,
    eMultimedia = 1,
    eCommunications = 2,
    ERole_enum_count = 3
} ERole;

typedef enum _AUDCLNT_SHAREMODE {
  AUDCLNT_SHAREMODE_SHARED,
  AUDCLNT_SHAREMODE_EXCLUSIVE
} AUDCLNT_SHAREMODE;

typedef LONGLONG REFERENCE_TIME;

typedef struct IPropertyStore IPropertyStore;
typedef struct IMMDeviceCollection IMMDeviceCollection;
typedef struct IMMNotificationClient IMMNotificationClient;

#undef INTERFACE
#define INTERFACE IMMDevice
DECLARE_INTERFACE_(IMMDevice, IUnknown) {
    BEGIN_INTERFACE

    // IUnknown methods
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppvObject) PURE;
    STDMETHOD_(ULONG,AddRef)(THIS) PURE;
    STDMETHOD_(ULONG,Release)(THIS) PURE;

    // IMMDevice methods
    STDMETHOD(Activate)(THIS_ REFIID iid, DWORD dwClsCtx, PROPVARIANT *pActivationParams, void **ppv) PURE;
    STDMETHOD(OpenPropertyStore)(THIS_ DWORD stgmAccess, IPropertyStore **ppProperties) PURE;
    STDMETHOD(GetId)(THIS_ LPWSTR *ppstrId) PURE;
    STDMETHOD(GetState)(THIS_ DWORD *pdwState) PURE;

    END_INTERFACE

#ifdef __cplusplus
    #define IMMDevice_Release(This) (This)->Release()
    #define IMMDevice_Activate(This,iid,dwClsCtx,pActivationParams,ppv) (This)->Activate(iid,dwClsCtx,pActivationParams,ppv)
#else
    #define IMMDevice_Release(This) (This)->lpVtbl->Release(This)
    #define IMMDevice_Activate(This,iid,dwClsCtx,pActivationParams,ppv) (This)->lpVtbl->Activate(This,iid,dwClsCtx,pActivationParams,ppv)
#endif
};

#undef INTERFACE
#define INTERFACE IMMDeviceEnumerator
DECLARE_INTERFACE_(IMMDeviceEnumerator, IUnknown) {
    BEGIN_INTERFACE

    // IUnknown methods
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppvObject) PURE;
    STDMETHOD_(ULONG,AddRef)(THIS) PURE;
    STDMETHOD_(ULONG,Release)(THIS) PURE;

    // IMMDeviceEnumerator methods
    STDMETHOD(EnumAudioEndpoints)(THIS_ EDataFlow dataFlow, DWORD dwStateMask, IMMDeviceCollection **ppDevices) PURE;
    STDMETHOD(GetDefaultAudioEndpoint)(THIS_ EDataFlow dataFlow, ERole role, IMMDevice **ppEndpoint) PURE;
    STDMETHOD(GetDevice)(THIS_ LPCWSTR pwstrId, IMMDevice **ppDevice) PURE;
    STDMETHOD(RegisterEndpointNotificationCallback)(THIS_ IMMNotificationClient *pClient) PURE;
    STDMETHOD(UnregisterEndpointNotificationCallback)(THIS_ IMMNotificationClient *pClient) PURE;

    END_INTERFACE

#ifdef __cplusplus
    #define IMMDeviceEnumerator_Release(This) (This)->Release()
    #define IMMDeviceEnumerator_GetDefaultAudioEndpoint(This,dataFlow,role,ppEndpoint) (This)->GetDefaultAudioEndpoint(dataFlow,role,ppEndpoint)
#else
    #define IMMDeviceEnumerator_Release(This) (This)->lpVtbl->Release(This)
    #define IMMDeviceEnumerator_GetDefaultAudioEndpoint(This,dataFlow,role,ppEndpoint) (This)->lpVtbl->GetDefaultAudioEndpoint(This,dataFlow,role,ppEndpoint)
#endif
};

#undef INTERFACE
#define INTERFACE IAudioClient
DECLARE_INTERFACE_(IAudioClient, IUnknown) {
    BEGIN_INTERFACE

    // IUnknown methods
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppvObject) PURE;
    STDMETHOD_(ULONG,AddRef)(THIS) PURE;
    STDMETHOD_(ULONG,Release)(THIS) PURE;

    // IAudioClient methods
    STDMETHOD(Initialize)(THIS_ AUDCLNT_SHAREMODE ShareMode, DWORD StreamFlags, REFERENCE_TIME hnsBufferDuration, REFERENCE_TIME hnsPeriodicity, const WAVEFORMATEX *pFormat, const GUID *AudioSessionGuid) PURE;
    STDMETHOD(GetBufferSize)(THIS_ UINT32 *pNumBufferFrames) PURE;
    STDMETHOD(GetStreamLatency)(THIS_ REFERENCE_TIME *phnsLatency) PURE;
    STDMETHOD(GetCurrentPadding)(THIS_ UINT32 *pNumPaddingFrames) PURE;
    STDMETHOD(IsFormatSupported)(THIS_ AUDCLNT_SHAREMODE ShareMode, const WAVEFORMATEX *pFormat, WAVEFORMATEX **ppClosestMatch) PURE;
    STDMETHOD(GetMixFormat)(THIS_ WAVEFORMATEX **ppDeviceFormat) PURE;
    STDMETHOD(GetDevicePeriod)(THIS_ REFERENCE_TIME *phnsDefaultDevicePeriod, REFERENCE_TIME *phnsMinimumDevicePeriod) PURE;
    STDMETHOD(Start)(THIS) PURE;
    STDMETHOD(Stop)(THIS) PURE;
    STDMETHOD(Reset)(THIS) PURE;
    STDMETHOD(SetEventHandle)(THIS_ HANDLE eventHandle) PURE;
    STDMETHOD(GetService)(THIS_ REFIID riid, void **ppv) PURE;

    END_INTERFACE

#ifdef __cplusplus
    #define IAudioClient_Release(This) (This)->Release()
    #define IAudioClient_Initialize(This,ShareMode,StreamFlags,hnsBufferDuration,hnsPeriodicity,pFormat,AudioSessionGuid) (This)->Initialize(ShareMode,StreamFlags,hnsBufferDuration,hnsPeriodicity,pFormat,AudioSessionGuid)
    #define IAudioClient_GetBufferSize(This,pNumBufferFrames) (This)->GetBufferSize(pNumBufferFrames)
    #define IAudioClient_GetCurrentPadding(This,pNumPaddingFrames) (This)->GetCurrentPadding(pNumPaddingFrames)
    #define IAudioClient_GetDevicePeriod(This,phnsDefaultDevicePeriod,phnsMinimumDevicePeriod) (This)->GetDevicePeriod(phnsDefaultDevicePeriod,phnsMinimumDevicePeriod)
    #define IAudioClient_Start(This) (This)->Start()
    #define IAudioClient_Stop(This) (This)->Stop()
    #define IAudioClient_GetService(This,riid,ppv) (This)->GetService(riid,ppv)
#else
    #define IAudioClient_Release(This) (This)->lpVtbl->Release(This)
    #define IAudioClient_Initialize(This,ShareMode,StreamFlags,hnsBufferDuration,hnsPeriodicity,pFormat,AudioSessionGuid) (This)->lpVtbl->Initialize(This,ShareMode,StreamFlags,hnsBufferDuration,hnsPeriodicity,pFormat,AudioSessionGuid)
    #define IAudioClient_GetBufferSize(This,pNumBufferFrames) (This)->lpVtbl->GetBufferSize(This,pNumBufferFrames)
    #define IAudioClient_GetCurrentPadding(This,pNumPaddingFrames) (This)->lpVtbl->GetCurrentPadding(This,pNumPaddingFrames)
    #define IAudioClient_GetDevicePeriod(This,phnsDefaultDevicePeriod,phnsMinimumDevicePeriod) (This)->lpVtbl->GetDevicePeriod(This,phnsDefaultDevicePeriod,phnsMinimumDevicePeriod)
    #define IAudioClient_Start(This) (This)->lpVtbl->Start(This)
    #define IAudioClient_Stop(This) (This)->lpVtbl->Stop(This)
    #define IAudioClient_GetService(This,riid,ppv) (This)->lpVtbl->GetService(This,riid,ppv)
#endif
};

#undef INTERFACE
#define INTERFACE IAudioRenderClient
DECLARE_INTERFACE_(IAudioRenderClient, IUnknown) {
    BEGIN_INTERFACE

    // IUnknown methods
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **ppvObject) PURE;
    STDMETHOD_(ULONG,AddRef)(THIS) PURE;
    STDMETHOD_(ULONG,Release)(THIS) PURE;

    // IAudioRenderClient methods
    STDMETHOD(GetBuffer)(THIS_ UINT32 NumFramesRequested, BYTE **ppData) PURE;
    STDMETHOD(ReleaseBuffer)(THIS_ UINT32 NumFramesWritten, DWORD dwFlags) PURE;

    END_INTERFACE

#ifdef __cplusplus
    #define IAudioRenderClient_Release(This) (This)->Release()
    #define IAudioRenderClient_GetBuffer(This,NumFramesRequested,ppData) (This)->GetBuffer(NumFramesRequested,ppData)
    #define IAudioRenderClient_ReleaseBuffer(This,NumFramesWritten,dwFlags) (This)->ReleaseBuffer(NumFramesWritten,dwFlags)
#else
    #define IAudioRenderClient_Release(This) (This)->lpVtbl->Release(This)
    #define IAudioRenderClient_GetBuffer(This,NumFramesRequested,ppData) (This)->lpVtbl->GetBuffer(This,NumFramesRequested,ppData)
    #define IAudioRenderClient_ReleaseBuffer(This,NumFramesWritten,dwFlags) (This)->lpVtbl->ReleaseBuffer(This,NumFramesWritten,dwFlags)
#endif
};


static const GUID CLSID_MMDeviceEnumerator = { 0xbcde0395, 0xe52f, 0x467c, { 0x8e,0x3d, 0xc4,0x57,0x92,0x91,0x69,0x2e } }; // bcde0395-e52f-467c-8e3d-c4579291692e
static const GUID IID_IMMDeviceEnumerator = { 0xa95664d2, 0x9614, 0x4f35, { 0xa7,0x46, 0xde,0x8d,0xb6,0x36,0x17,0xe6 } }; // a95664d2-9614-4f35-a746-de8db63617e6

static const GUID IID_IAudioClient = { 0x1cb9ad4c, 0xdbfa, 0x4c32, { 0xb1,0x78, 0xc2,0xf5,0x68,0xa7,0x03,0xb2 } }; // 1cb9ad4c-dbfa-4c32-b178-c2f568a703b2
static const GUID IID_IAudioRenderClient = { 0xf294acfc, 0x3146, 0x4483, { 0xa7,0xbf, 0xad,0xdc,0xa7,0xc2,0x60,0xe2 } }; // f294acfc-3146-4483-a7bf-addca7c260e2

