// Read-only Core Audio endpoint transition observer, Windows 10/Server 2022 SDK.
// Build from VS x64 Native Tools prompt:
// cl /nologo /EHsc /W4 /std:c++17 endpoint-watch.cpp ole32.lib propsys.lib uuid.lib
// Run in interactive guest: endpoint-watch.exe 120 > endpoint-watch-local.txt
// Keep device identifiers in private project evidence; sanitize before publication.
// No device/registry/driver writes. This measures endpoint state, not ACL or audibility.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

struct Event { ULONGLONG tick; const wchar_t* kind; DWORD value; wchar_t id[1024]; };
class Watch final : public IMMNotificationClient {
    std::atomic<ULONG> refs{1};
    SRWLOCK lock = SRWLOCK_INIT;
    Event events[128]{};
    unsigned count=0;
    std::atomic<unsigned> dropped{0};
    HRESULT record(const wchar_t* kind,LPCWSTR id,DWORD value) noexcept {
        if (!TryAcquireSRWLockExclusive(&lock)) { ++dropped; return S_OK; }
        if (count < 128) {
            Event& e=events[count++];
            e.tick=GetTickCount64(); e.kind=kind; e.value=value;
            wcsncpy_s(e.id, _countof(e.id), id ? id : L"", _TRUNCATE);
        } else ++dropped;
        ReleaseSRWLockExclusive(&lock);
        return S_OK;
    }
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** pp) override {
        if (!pp) return E_POINTER; *pp=nullptr;
        if (iid==__uuidof(IUnknown)||iid==__uuidof(IMMNotificationClient)) {
            *pp=static_cast<IMMNotificationClient*>(this); AddRef(); return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG n=--refs; if (!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR id,DWORD state) override { return record(L"STATE",id,state); }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR id) override { return record(L"ADD",id,0); }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR id) override { return record(L"REMOVE",id,0); }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow,ERole role,LPCWSTR id) override {
        return record(L"DEFAULT",id,(static_cast<DWORD>(flow)<<16)|static_cast<DWORD>(role));
    }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR id,const PROPERTYKEY key) override {
        return record(L"PROPERTY_PID",id,key.pid);
    }
    void drain() {
        Event local[128]; unsigned n;
        AcquireSRWLockExclusive(&lock); n=count;
        for(unsigned i=0;i<n;++i) local[i]=events[i];
        count=0; ReleaseSRWLockExclusive(&lock);
        for(unsigned i=0;i<n;++i) {
            const auto& e=local[i];
            wprintf(L"%llu EVENT %ls value=0x%08lX id=%ls\n",e.tick,e.kind,e.value,e.id);
        }
        unsigned lost=dropped.exchange(0);
        if(lost) wprintf(L"%llu DROPPED %u\n",GetTickCount64(),lost);
    }
};
static void snapshot(IMMDeviceEnumerator* en) {
    IMMDeviceCollection* col=nullptr;
    HRESULT hr=en->EnumAudioEndpoints(eRender,DEVICE_STATEMASK_ALL,&col);
    if(FAILED(hr)) { wprintf(L"%llu ENUM_ERROR 0x%08lX\n",GetTickCount64(),static_cast<ULONG>(hr)); return; }
    UINT n=0; hr=col->GetCount(&n);
    if(FAILED(hr)) { wprintf(L"COUNT_ERROR 0x%08lX\n",static_cast<ULONG>(hr)); col->Release(); return; }
    wprintf(L"%llu SNAPSHOT render_count=%u\n",GetTickCount64(),n);
    for(UINT i=0;i<n;++i) {
        IMMDevice* dev=nullptr;
        if(FAILED(col->Item(i,&dev))) continue;
        LPWSTR id=nullptr; DWORD state=0;
        HRESULT a=dev->GetId(&id), b=dev->GetState(&state);
        wprintf(L"  id=%ls state=0x%08lX id_hr=0x%08lX state_hr=0x%08lX",id?id:L"",state,static_cast<ULONG>(a),static_cast<ULONG>(b));
        IPropertyStore* store=nullptr;
        if(SUCCEEDED(dev->OpenPropertyStore(STGM_READ,&store))) {
            PROPVARIANT v; PropVariantInit(&v);
            if(SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName,&v)) && v.vt==VT_LPWSTR)
                wprintf(L" name=%ls",v.pwszVal?v.pwszVal:L"");
            PropVariantClear(&v); store->Release();
        }
        wprintf(L"\n"); CoTaskMemFree(id); dev->Release();
    }
    col->Release();
    for(int role=0;role<3;++role) {
        IMMDevice* dev=nullptr;
        hr=en->GetDefaultAudioEndpoint(eRender,static_cast<ERole>(role),&dev);
        LPWSTR id=nullptr;
        if(SUCCEEDED(hr)) { hr=dev->GetId(&id); dev->Release(); }
        wprintf(L"  default_role=%d hr=0x%08lX id=%ls\n",role,static_cast<ULONG>(hr),id?id:L"");
        CoTaskMemFree(id);
    }
    fflush(stdout);
}
int wmain(int argc,wchar_t** argv) {
    unsigned long seconds=argc>1?wcstoul(argv[1],nullptr,10):120;
    if(seconds<1||seconds>3600) return 2;
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(hr)) return 3;
    IMMDeviceEnumerator* en=nullptr;
    hr=CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&en));
    if(FAILED(hr)) { wprintf(L"CoCreateInstance 0x%08lX\n",static_cast<ULONG>(hr)); CoUninitialize(); return 4; }
    Watch* w=new Watch;
    hr=en->RegisterEndpointNotificationCallback(w);
    if(FAILED(hr)) { wprintf(L"Register 0x%08lX\n",static_cast<ULONG>(hr)); w->Release(); en->Release(); CoUninitialize(); return 5; }
    wprintf(L"Monotonic milliseconds. States: ACTIVE=1 DISABLED=2 NOTPRESENT=4 UNPLUGGED=8\n");
    const ULONGLONG end=GetTickCount64()+static_cast<ULONGLONG>(seconds)*1000;
    do { w->drain(); snapshot(en); Sleep(500); } while(GetTickCount64()<end);
    hr=en->UnregisterEndpointNotificationCallback(w);
    w->drain(); w->Release(); en->Release(); CoUninitialize();
    return FAILED(hr)?6:0;
}
