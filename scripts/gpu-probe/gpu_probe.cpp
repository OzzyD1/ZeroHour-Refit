// gpu_probe.cpp
// ZeroHour-Refit: a tiny test program, not part of the game.
//
// It opens a window and keeps the GPU busy drawing colours, so you can see in
// Task Manager or the NVIDIA tray icon which GPU it runs on. It is built in
// several variants that create the renderer in different ways, to find out
// which way gets the dedicated GPU on a hybrid laptop:
//
//   gpu_probe_d3d8.exe       Direct3D 8 with the Optimus/AMD exports, like the game today
//   gpu_probe_d3d9.exe       Direct3D 9 with the same exports, like the game after Phase 3
//   gpu_probe_d3d9on12.exe   Direct3D 9 created on top of Direct3D 12, on the GPU that
//                            Windows reports as "high performance". No exports.
//
// Build (from Linux, see build.sh):
//   i686-w64-mingw32-g++ -O2 -DPROBE_D3D8 gpu_probe.cpp -o gpu_probe_d3d8.exe -mwindows -ld3d8 -static

#include <windows.h>
#include <stdio.h>

#if defined(PROBE_D3D8)
#include <d3d8.h>
#define PROBE_NAME "Direct3D 8 + exports"
#define PROBE_EXPORTS 1
#elif defined(PROBE_D3D9)
#include <d3d9.h>
#define PROBE_NAME "Direct3D 9 + exports"
#define PROBE_EXPORTS 1
#elif defined(PROBE_D3D9ON12)
#include <d3d9.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#define PROBE_NAME "Direct3D 9 on 12, high-performance GPU"
#define PROBE_EXPORTS 0
#else
#error Define PROBE_D3D8, PROBE_D3D9 or PROBE_D3D9ON12
#endif

#if PROBE_EXPORTS
// The same two markers the game exports. The NVIDIA and AMD drivers look for
// them in the exe when it starts.
extern "C"
{
	__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

static bool g_running = true;

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_CLOSE || (msg == WM_KEYDOWN && wParam == VK_ESCAPE))
	{
		g_running = false;
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wParam, lParam);
}

static void fail(const char *what, HRESULT hr)
{
	char text[512];
	snprintf(text, sizeof(text), "%s failed (error 0x%08lX).\n\nProbe: %s", what, (unsigned long)hr, PROBE_NAME);
	MessageBoxA(nullptr, text, "GPU probe", MB_OK | MB_ICONERROR);
}

// A slowly changing colour, so you can see the window is alive.
static DWORD frameColour(DWORD tick)
{
	const BYTE r = (BYTE)((tick / 8) % 256);
	const BYTE g = (BYTE)((tick / 13) % 256);
	const BYTE b = (BYTE)((tick / 21) % 256);
	return 0xFF000000u | (r << 16) | (g << 8) | b;
}

#if defined(PROBE_D3D9ON12)
// Mirrors D3D9ON12_ARGS from the Windows SDK header d3d9on12.h, which MinGW lacks.
struct D3D9On12Args
{
	BOOL Enable9On12;
	IUnknown *pD3D12Device;
	IUnknown *ppD3D12Queues[2];
	UINT NumQueues;
	UINT NodeMask;
};
typedef IDirect3D9 *(WINAPI *Direct3DCreate9On12Func)(UINT sdkVersion, D3D9On12Args *args, UINT numArgs);
typedef HRESULT (WINAPI *CreateDXGIFactory1Func)(REFIID riid, void **factory);
typedef HRESULT (WINAPI *D3D12CreateDeviceFunc)(IUnknown *adapter, D3D_FEATURE_LEVEL level, REFIID riid, void **device);

// Asks Windows for the high-performance GPU and makes a Direct3D 12 device on it.
static bool createHighPerformanceD3D12Device(IUnknown **device, char *adapterName, size_t adapterNameSize)
{
	HMODULE dxgi = LoadLibraryA("dxgi.dll");
	HMODULE d3d12 = LoadLibraryA("d3d12.dll");
	if (!dxgi || !d3d12)
	{
		fail("Loading dxgi.dll or d3d12.dll", E_FAIL);
		return false;
	}
	CreateDXGIFactory1Func createFactory = (CreateDXGIFactory1Func)GetProcAddress(dxgi, "CreateDXGIFactory1");
	D3D12CreateDeviceFunc createDevice = (D3D12CreateDeviceFunc)GetProcAddress(d3d12, "D3D12CreateDevice");
	if (!createFactory || !createDevice)
	{
		fail("Finding CreateDXGIFactory1 or D3D12CreateDevice", E_FAIL);
		return false;
	}

	IDXGIFactory6 *factory = nullptr;
	HRESULT hr = createFactory(__uuidof(IDXGIFactory6), (void **)&factory);
	if (FAILED(hr))
	{
		fail("CreateDXGIFactory1 (IDXGIFactory6)", hr);
		return false;
	}

	IDXGIAdapter1 *adapter = nullptr;
	hr = factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), (void **)&adapter);
	factory->Release();
	if (FAILED(hr))
	{
		fail("EnumAdapterByGpuPreference", hr);
		return false;
	}

	DXGI_ADAPTER_DESC1 desc;
	adapter->GetDesc1(&desc);
	WideCharToMultiByte(CP_ACP, 0, desc.Description, -1, adapterName, (int)adapterNameSize, nullptr, nullptr);

	hr = createDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), (void **)device);
	adapter->Release();
	if (FAILED(hr))
	{
		fail("D3D12CreateDevice", hr);
		return false;
	}
	return true;
}
#endif

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int)
{
	WNDCLASSA wc = {};
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = instance;
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wc.lpszClassName = "GpuProbe";
	RegisterClassA(&wc);

	HWND hwnd = CreateWindowA("GpuProbe", "GPU probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
		CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720, nullptr, nullptr, instance, nullptr);

	char adapterName[256] = "unknown";
	HRESULT hr;

#if defined(PROBE_D3D8)
	IDirect3D8 *d3d = Direct3DCreate8(D3D_SDK_VERSION);
	if (!d3d) { fail("Direct3DCreate8", E_FAIL); return 1; }
	D3DADAPTER_IDENTIFIER8 id;
	if (SUCCEEDED(d3d->GetAdapterIdentifier(D3DADAPTER_DEFAULT, D3DENUM_NO_WHQL_LEVEL, &id)))
		lstrcpynA(adapterName, id.Description, sizeof(adapterName));
	D3DDISPLAYMODE mode;
	d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode);
	D3DPRESENT_PARAMETERS pp = {};
	pp.Windowed = TRUE;
	pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
	pp.BackBufferFormat = mode.Format;
	IDirect3DDevice8 *device = nullptr;
	hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &device);
	if (FAILED(hr))
		hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &device);
	if (FAILED(hr)) { fail("IDirect3D8::CreateDevice", hr); return 1; }
#else
	IDirect3D9 *d3d = nullptr;
#if defined(PROBE_D3D9ON12)
	IUnknown *device12 = nullptr;
	if (!createHighPerformanceD3D12Device(&device12, adapterName, sizeof(adapterName)))
		return 1;
	Direct3DCreate9On12Func create9On12 = (Direct3DCreate9On12Func)GetProcAddress(LoadLibraryA("d3d9.dll"), "Direct3DCreate9On12");
	if (!create9On12) { fail("Finding Direct3DCreate9On12 in d3d9.dll", E_FAIL); return 1; }
	D3D9On12Args args = {};
	args.Enable9On12 = TRUE;
	args.pD3D12Device = device12;
	d3d = create9On12(D3D_SDK_VERSION, &args, 1);
	if (!d3d) { fail("Direct3DCreate9On12", E_FAIL); return 1; }
#else
	d3d = Direct3DCreate9(D3D_SDK_VERSION);
	if (!d3d) { fail("Direct3DCreate9", E_FAIL); return 1; }
	D3DADAPTER_IDENTIFIER9 id;
	if (SUCCEEDED(d3d->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id)))
		lstrcpynA(adapterName, id.Description, sizeof(adapterName));
#endif
	D3DPRESENT_PARAMETERS pp = {};
	pp.Windowed = TRUE;
	pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
	pp.BackBufferFormat = D3DFMT_UNKNOWN;
	IDirect3DDevice9 *device = nullptr;
	hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &device);
	if (FAILED(hr))
		hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &device);
	if (FAILED(hr)) { fail("IDirect3D9::CreateDevice", hr); return 1; }
#endif

	// With Optimus the adapter name can still say AMD while the NVIDIA GPU does the
	// work, so the title is only a hint. The tray icon and Task Manager decide.
	char title[512];
	snprintf(title, sizeof(title), "GPU probe: %s | adapter: %s | Esc to quit", PROBE_NAME, adapterName);
	SetWindowTextA(hwnd, title);

	while (g_running)
	{
		MSG msg;
		while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}

		device->Clear(0, nullptr, D3DCLEAR_TARGET, frameColour(GetTickCount()), 1.0f, 0);
		device->BeginScene();
		device->EndScene();
		device->Present(nullptr, nullptr, nullptr, nullptr);
	}

	device->Release();
	d3d->Release();
	return 0;
}
