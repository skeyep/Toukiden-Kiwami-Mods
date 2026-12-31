// D3D9 is used on this build for a single HAL capabilities probe before D3D11.
// On a private desktop there can be no active monitor associated with D3D9.
// Reuse the actual hardware profile read in the same session by qa/probe9.
struct Caps9Test { DWORD display[4], caps[76]; };
static Caps9Test hw={};
struct QaD9 {void** vt;};
static void* devVt[8],*d9Vt[17];
static QaD9 qaD9{d9Vt},qaDev9{devVt};
static ULONG WINAPI qaRelease9(void*){return 0;}
static HRESULT WINAPI qaMode9(void*,UINT adapter,void* out){
    if(adapter||!out)return E_INVALIDARG;
    memcpy(out,hw.display,16);return S_OK;
}
static HRESULT WINAPI qaCaps9(void*,void* out){memcpy(out,hw.caps,sizeof(hw.caps));return S_OK;}
static HRESULT WINAPI qaMake9(void*,UINT adapter,UINT type,HWND,DWORD,void*,void** out){
    if(adapter||type!=1||!out)return E_INVALIDARG;
    *out=&qaDev9;return S_OK;
}
using Get9=void*(WINAPI*)(UINT);
static Get9 oldD9=nullptr;
static void* WINAPI qaD3d9(UINT sdk){
    char path[MAX_PATH];sprintf_s(path,"%s\\hardware.bin",qaDir);FILE* f=nullptr;
    if(fopen_s(&f,path,"rb"))return oldD9(sdk);auto ok=fread(&hw,sizeof(hw),1,f);fclose(f);
    if(!ok||sdk!=32||!hw.display[0]||hw.caps[0]!=1)return oldD9(sdk);
    d9Vt[2]=devVt[2]=(void*)qaRelease9;d9Vt[8]=(void*)qaMode9;d9Vt[16]=(void*)qaMake9;devVt[7]=(void*)qaCaps9;
    logLine("private desktop HAL %lu x %lu",hw.display[0],hw.display[1]);
    return &qaD9;
}
