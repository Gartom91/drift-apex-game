// Nagrywa kolejne obrazy jednego okna gry, razem z klatkami wygenerowanymi przez DLSS: okno.exe <pid> <ile> <folder> [co która] [x y w h]
// Obrazy trafiają najpierw do pamięci, a dopiero potem na dysk, więc nagrywanie nie spowalnia gry. Zapisuje też czasy, w jakich obrazy pojawiały się na ekranie.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
using namespace winrt; using namespace winrt::Windows::Graphics::Capture; using namespace winrt::Windows::Graphics::DirectX; using namespace winrt::Windows::Graphics::DirectX::Direct3D11;
static DWORD Pid; static HWND Win;
static BOOL CALLBACK Find(HWND h, LPARAM) { DWORD p = 0; GetWindowThreadProcessId(h, &p); RECT r; if (p == Pid && IsWindowVisible(h) && GetClientRect(h, &r) && r.right > 600) { Win = h; return FALSE; } return TRUE; }
int main(int n, char** a)
{
	if (n < 4) return 1; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); Pid = DWORD(atoi(a[1])); const int Want = atoi(a[2]); const std::string Dir = a[3]; const int Each = n > 4 ? atoi(a[4]) : 1; int X = 0, Y = 0, W = 0, H = 0; if (n > 8) { X = atoi(a[5]); Y = atoi(a[6]); W = atoi(a[7]); H = atoi(a[8]); }
	init_apartment(apartment_type::multi_threaded); EnumWindows(Find, 0); if (!Win) { std::puts("brak okna"); return 2; }
	com_ptr<ID3D11Device> D; com_ptr<ID3D11DeviceContext> C; check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, D.put(), nullptr, C.put()));
	com_ptr<::IInspectable> I; check_hresult(CreateDirect3D11DeviceFromDXGIDevice(D.as<IDXGIDevice>().get(), I.put())); const auto Dev = I.as<IDirect3DDevice>();
	GraphicsCaptureItem Item{nullptr}; check_hresult(get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>()->CreateForWindow(Win, guid_of<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>(), put_abi(Item)));
	const auto Size = Item.Size(); if (!W) { W = Size.Width; H = Size.Height; } auto Pool = Direct3D11CaptureFramePool::CreateFreeThreaded(Dev, DirectXPixelFormat::B8G8R8A8UIntNormalized, 6, Size); auto Ses = Pool.CreateCaptureSession(Item); Ses.IsCursorCaptureEnabled(false); try { Ses.MinUpdateInterval(std::chrono::milliseconds(1)); } catch (...) {} try { Ses.IsBorderRequired(false); } catch (...) {}
	D3D11_TEXTURE2D_DESC T{}; T.Width = W; T.Height = H; T.MipLevels = T.ArraySize = 1; T.Format = DXGI_FORMAT_B8G8R8A8_UNORM; T.SampleDesc.Count = 1; T.Usage = D3D11_USAGE_STAGING; T.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	std::vector<com_ptr<ID3D11Texture2D>> Tex(Want); for (auto& t : Tex) check_hresult(D->CreateTexture2D(&T, nullptr, t.put())); std::vector<double> At(Want); std::atomic<int> Got = 0; int Seen = 0; std::mutex M; const HANDLE Done = CreateEvent(nullptr, TRUE, FALSE, nullptr);
	Pool.FrameArrived([&](const Direct3D11CaptureFramePool& P, const auto&) { std::lock_guard<std::mutex> G(M); const auto F = P.TryGetNextFrame(); if (!F || Got >= Want || Seen++ % Each) return; com_ptr<ID3D11Texture2D> S; check_hresult(F.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>()->GetInterface(IID_PPV_ARGS(S.put()))); const D3D11_BOX B{UINT(X), UINT(Y), 0, UINT(X + W), UINT(Y + H), 1}; C->CopySubresourceRegion(Tex[Got].get(), 0, 0, 0, 0, S.get(), 0, &B); C->Flush(); At[Got] = double(F.SystemRelativeTime().count()) / 1e4; if (++Got == Want) SetEvent(Done); });
	Ses.StartCapture(); WaitForSingleObject(Done, 20000); Ses.Close(); Pool.Close(); std::lock_guard<std::mutex> G(M); const int N = Got; std::printf("obrazy %d, okno %dx%d, odstępy ms:", N, Size.Width, Size.Height); for (int i = 1; i < N; i++) std::printf(" %.1f", At[i] - At[i - 1]); std::puts("");
	for (int i = 0; i < N; i++)
	{
		D3D11_MAPPED_SUBRESOURCE R; check_hresult(C->Map(Tex[i].get(), 0, D3D11_MAP_READ, 0, &R)); char f[600]; std::snprintf(f, sizeof f, "%s_%03d.bmp", Dir.c_str(), i); FILE* F = std::fopen(f, "wb"); if (!F) return 3;
		BITMAPFILEHEADER h{0x4D42, DWORD(54 + W * H * 4), 0, 0, 54}; BITMAPINFOHEADER b{40, W, -H, 1, 32, 0}; std::fwrite(&h, 14, 1, F); std::fwrite(&b, 40, 1, F); for (int y = 0; y < H; y++) std::fwrite(static_cast<const char*>(R.pData) + y * R.RowPitch, 4, W, F); std::fclose(F); C->Unmap(Tex[i].get(), 0);
	}
	return 0;
}
