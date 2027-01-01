// Atrapy UE dla testów PT: pt-render.test.mjs wycina PRAWDZIWE funkcje z DriftMenu.cpp i kompiluje cały DriftQuality.cpp z tym nagłówkiem.
// Nie uruchamia silnika ani GPU. Czas, okno, shadery, sygnały GPU i cvary ustawia test.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#define TEXT(x) x
#define WITH_EDITOR 1
#define UE_LOG(...) ((void)0)
using TCHAR = char; using int32 = int; using uint32 = unsigned;
namespace ESearchCase { enum Type { CaseSensitive }; }

struct FString
{
	std::string s;
	FString() = default; FString(const char* c) : s(c) {}
	const char* operator*() const { return s.c_str(); }
	bool IsEmpty() const { return s.empty(); } void Reset() { s.clear(); }
	bool Equals(const FString& o, ESearchCase::Type) const { return s == o.s; }
	bool StartsWith(const char* p) const { return s.rfind(p, 0) == 0; }
	bool Contains(const char* p) const { return s.find(p) != std::string::npos; }
	FString& operator+=(const FString& o) { s += o.s; return *this; }
	friend FString operator+(const FString& a, const FString& b) { return FString((a.s + b.s).c_str()); }
	template <class... A> static FString Printf(const char* f, A... a) { char b[8192]; std::snprintf(b, sizeof(b), f, a...); return FString(b); }
	friend bool operator==(const FString& a, const FString& b) { return a.s == b.s; }
	friend bool operator!=(const FString& a, const FString& b) { return a.s != b.s; }
	friend bool operator<(const FString& a, const FString& b) { return a.s < b.s; }
};
struct FName { FName() = default; FName(const char*) {} };
struct FText { static FString FromString(const FString& s) { return s; } };

template <class K, class V> struct TMap
{
	std::map<K, V> m;
	TMap() = default; TMap(std::initializer_list<std::pair<const K, V>> l) : m(l) {}
	bool Contains(const K& k) const { return m.count(k) != 0; } void Add(const K& k, const V& v) { m[k] = v; }
	V& operator[](const K& k) { return m[k]; } const V* Find(const K& k) const { auto i = m.find(k); return i == m.end() ? nullptr : &i->second; }
};
template <class T> struct TOptional : std::optional<T>
{
	using std::optional<T>::optional; TOptional() = default;
	TOptional& operator=(const T& v) { this->emplace(v); return *this; }
	const T& GetValue() const { return **this; } void Reset() { this->reset(); }
};
enum class ESPMode { ThreadSafe };
template <class T> struct TSharedRef
{
	std::shared_ptr<T> p;
	T* operator->() const { return p.get(); }
};
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedPtr
{
	std::shared_ptr<T> p;
	TSharedPtr() = default; TSharedPtr(std::nullptr_t) {} TSharedPtr(std::shared_ptr<T> q) : p(q) {}
	template <class U> TSharedPtr(const TSharedRef<U>& r) : p(r.p) {}
	T* operator->() const { return p.get(); } T* Get() const { return p.get(); }
	explicit operator bool() const { return !!p; } bool IsValid() const { return !!p; } void Reset() { p.reset(); }
	TSharedRef<T> ToSharedRef() const { return TSharedRef<T>{p}; }
};
template <class T> struct TWeakObjectPtr
{
	T* p = nullptr;
	TWeakObjectPtr() = default; TWeakObjectPtr(T* q) : p(q) {}
	TWeakObjectPtr& operator=(T* q) { p = q; return *this; }
	bool IsValid() const { return p && p->bAlive; } T* operator->() const { return p; } void Reset() { p = nullptr; }
};

// ── czas, aplikacja, ticker ──
inline double GNow = 1000.0, GDelta = 1.0 / 60;
struct FPlatformTime { static double Seconds() { return GNow; } };
inline bool GUnattended = false, GExitRequested = false;
struct FApp { static double GetDeltaTime() { return GDelta; } static bool IsUnattended() { return GUnattended; } };
struct FPlatformMisc { static void RequestExit(bool) { GExitRequested = true; } static const char* GetDefaultLanguage() { return "pl"; } };
struct FMath
{
	static double Min(double a, double b) { return a < b ? a : b; } static double Max(double a, double b) { return a > b ? a : b; }
	static float Abs(float a) { return std::fabs(a); } static double Abs(double a) { return std::fabs(a); }
	static double Sign(double a) { return (a > 0) - (a < 0); } static int Clamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
};
struct FVector2D
{
	double X = 0, Y = 0; FVector2D() = default; FVector2D(double x, double y) : X(x), Y(y) {}
	bool operator==(const FVector2D& o) const { return X == o.X && Y == o.Y; } bool IsZero() const { return !X && !Y; }
	static const FVector2D ZeroVector;
};
inline const FVector2D FVector2D::ZeroVector{};
namespace EGuidFormats { enum Type { Digits }; }
struct FGuid { int n = 0; static FGuid NewGuid() { static int i = 0; return FGuid{++i}; } FString ToString(EGuidFormats::Type) const { return FString::Printf("%032x", n); } };

struct FTickerDelegate
{
	std::function<bool(float)> f;
	template <class T> static FTickerDelegate CreateUObject(T* o, bool (T::*m)(float)) { return {[o, m](float d) { return (o->*m)(d); }}; }
};
struct FTSTicker
{
	struct FDelegateHandle { int id = 0; void Reset() { id = 0; } };
	std::map<int, std::function<bool(float)>> q; int next = 0;
	static FTSTicker& GetCoreTicker() { static FTSTicker t; return t; }
	FDelegateHandle AddTicker(const FTickerDelegate& d) { q[++next] = d.f; return {next}; }
	static void RemoveTicker(FDelegateHandle h) { GetCoreTicker().q.erase(h.id); }
	void Tick() { auto copy = q; for (auto& [id, f] : copy) if (q.count(id) && !f((float)GDelta)) q.erase(id); }
};

// ── cvary i RHI ──
struct IConsoleVariable
{
	std::string v;
	float GetFloat() const { return std::stof(v); } int GetInt() const { return (int)std::stof(v); } bool GetBool() const { return GetInt() != 0; }
	FString GetString() const { return FString(v.c_str()); }
	void SetWithCurrentPriority(float x) { char b[64]; std::snprintf(b, sizeof(b), "%g", x); v = b; }
	void SetWithCurrentPriority(int x) { v = std::to_string(x); }
	void SetWithCurrentPriority(const char* x) { v = x; }
};
struct IConsoleManager
{
	std::map<std::string, IConsoleVariable> vars;
	static IConsoleManager& Get() { static IConsoleManager m; return m; }
	IConsoleVariable* FindConsoleVariable(const char* n) { auto i = vars.find(n); return i == vars.end() ? nullptr : &i->second; }
};
inline bool GRHISupportsRayTracing = true, GRHISupportsRayTracingShaders = true, GRayTracingEnabled = true;
inline bool IsRayTracingEnabled() { return GRayTracingEnabled; }
inline uint32 GPrecacheJobs = 0; inline int32 GRemainingShaderJobs = 0;
struct PipelineStateCache { static uint32 NumActivePrecacheRequests() { return GPrecacheJobs; } };
struct FShaderCompilingManagerStub { int32 GetNumRemainingJobs() const { return GRemainingShaderJobs; } };
inline FShaderCompilingManagerStub GShaderStub; inline FShaderCompilingManagerStub* GShaderCompilingManager = &GShaderStub;

// ── pliki / wiersz poleceń ──
struct FCommandLine { static const char* Get() { return ""; } };
struct FParse { template <class T> static bool Value(const char*, const char*, T&) { return false; } static bool Param(const char*, const char*) { return false; } };
struct FFileHelper { static bool LoadFileToString(FString&, const char*) { return false; } static bool SaveStringToFile(const FString&, const char*) { return true; } };
inline FString DriftFrameGenFile() { return FString("framegen"); }
struct DriftFrames { static void Start() {} static void Generate(int) {} static bool Synced() { return false; } };
struct UStreamlineLibraryDLSSG { static void GetDLSSGFrameTiming(float&, int32&) {} };

// ── Slate ──
struct FLinearColor { float r = 0, g = 0, b = 0; FLinearColor() = default; FLinearColor(float a, float b_, float c) : r(a), g(b_), b(c) {} static const FLinearColor White; };
inline const FLinearColor FLinearColor::White{1, 1, 1};
struct FCoreStyle { static FCoreStyle& Get() { static FCoreStyle s; return s; } const void* GetBrush(const char*) { return nullptr; } static int GetDefaultFontStyle(const char*, int) { return 0; } };
enum { HAlign_Center, VAlign_Center };
struct SWindow { bool bMinimized = false; bool IsWindowMinimized() const { return bMinimized; } void RequestDestroyWindow() {} };
struct FViewport {};
struct SBorder { virtual ~SBorder() = default; };
struct STextBlock {};
class FDriftRenderChange;
struct SDriftRenderCover : SBorder { void TrackPaint(const TSharedRef<FDriftRenderChange>&) {} };
template <class T> struct TBuilder
{
	std::shared_ptr<T> p = std::make_shared<T>();
#define CHAIN(N) template <class... A> TBuilder& N(A&&...) { return *this; }
	CHAIN(BorderImage) CHAIN(BorderBackgroundColor) CHAIN(HAlign) CHAIN(VAlign) CHAIN(Text) CHAIN(ColorAndOpacity) CHAIN(Font)
#undef CHAIN
	template <class U> TBuilder& operator[](U&&) { return *this; }
	operator TSharedRef<T>() const { return TSharedRef<T>{p}; }
};
#define SNew(T) TBuilder<T>()
struct FSlateRendererStub
{
	int bound = 0;
	struct FEvent { FSlateRendererStub* r; template <class... A> int AddSP(A&&...) { return ++r->bound; } void Remove(int) { --r->bound; } };
	FEvent OnBackBufferReadyToPresent() { return FEvent{this}; }
};
struct FSlateApplication
{
	FSlateRendererStub renderer;
	static FSlateApplication& Get() { static FSlateApplication a; return a; }
	static bool IsInitialized() { return true; }
	FSlateRendererStub* GetRenderer() { return &renderer; }
};

// ── sygnały GPU: stan ustawia test ──
inline bool GCoverReady = false, GSceneSubmitted = false, GSceneReady = false; inline int GExpectCalls = 0; inline bool GExpectedPt = false;
class FDriftRenderChange
{
public:
	FDriftRenderChange(FViewport*, SWindow*) { GCoverReady = GSceneSubmitted = GSceneReady = false; }
	void Present() {} void Done() {}
	void ExpectScene(bool bPt) { GExpectCalls++; GExpectedPt = bPt; GSceneSubmitted = GSceneReady = false; }
	bool CoverReady() const { return GCoverReady; } bool SceneReady() const { return GSceneReady; } bool SceneSubmitted() const { return GSceneSubmitted; }
};
struct FSceneViewExtensions { template <class T> static TSharedPtr<T> NewExtension(FViewport* v, SWindow* w) { return TSharedPtr<T>(std::make_shared<T>(v, w)); } };

// ── świat, viewport ──
struct FEngineShowFlags { bool PathTracing = false; void SetPathTracing(bool b) { PathTracing = b; } };
struct UGameViewportClient
{
	std::shared_ptr<SWindow> Window = std::make_shared<SWindow>(); FViewport Vp; FViewport* Viewport = &Vp; FEngineShowFlags EngineShowFlags; int covers = 0;
	TSharedPtr<SWindow> GetWindow() { return TSharedPtr<SWindow>(Window); }
	template <class T> void AddViewportWidgetContent(T&&, int) { covers++; }
	template <class T> void RemoveViewportWidgetContent(T&&) { covers--; }
};
struct UEngine { UGameViewportClient* GameViewport = nullptr; };
inline UGameViewportClient GViewport; inline UEngine GEngineObj{&GViewport}; inline UEngine* GEngine = &GEngineObj;
inline int32 GShapes = 0;
struct ADriftGameMode { static int32 Shapes() { return GShapes; } int updates = 0, ptChanges = 0; void UpdateTrackRenderMode(bool c) { updates++; if (c) ptChanges++; } };
inline ADriftGameMode GGameMode;
struct UWorld { template <class T> T* GetAuthGameMode() { return &GGameMode; } };
inline UWorld GWorld;
struct UGameplayStatics { static void OpenLevel(UWorld*, const char*, bool) {} };

// ── klawisze ──
struct FKey
{
	std::string n; FKey() = default; FKey(const char* c) : n(c) {}
	bool operator==(const FKey& o) const { return n == o.n; } bool operator<(const FKey& o) const { return n < o.n; }
	bool IsGamepadKey() const { return n.rfind("Gamepad_", 0) == 0; } bool IsMouseButton() const { return n.find("Mouse") != std::string::npos; }
};
namespace EKeys
{
#define K(N) inline const FKey N{#N};
	K(Up) K(Down) K(Left) K(Right) K(W) K(S) K(A) K(D) K(F) K(R) K(F11) K(Enter) K(SpaceBar) K(Escape) K(BackSpace)
	K(Gamepad_LeftX) K(Gamepad_LeftY) K(Gamepad_RightX) K(Gamepad_DPad_Up) K(Gamepad_DPad_Down) K(Gamepad_DPad_Left) K(Gamepad_DPad_Right)
	K(Gamepad_FaceButton_Bottom) K(Gamepad_FaceButton_Right) K(Gamepad_Special_Right)
#undef K
}
struct FAnalogInputEvent { FKey k; float v; FKey GetKey() const { return k; } float GetAnalogValue() const { return v; } };

// ── gra ──
struct FDriftRace { FString Mode = "race"; };
// ── JSON (tyle, ile używają Settings i ProfileWithPathTracingFallback) ──
struct FJsonObject;
struct FJsonValueStub
{
	enum Kind { Null, Bool, Num, Str, Arr, Obj } k = Null; bool b = false; double n = 0; std::string s;
	std::vector<FJsonValueStub> a; TSharedPtr<FJsonObject> o;
};
struct FJsonObject
{
	std::map<std::string, FJsonValueStub> f;
	const FJsonValueStub* At(const char* n, FJsonValueStub::Kind k) const { auto i = f.find(n); return i != f.end() && i->second.k == k ? &i->second : nullptr; }
	bool HasField(const char* n) const { return f.count(n) != 0; }
	bool TryGetObjectField(const char* n, const TSharedPtr<FJsonObject>*& out) const { auto v = At(n, FJsonValueStub::Obj); if (v) out = &v->o; return !!v; }
	bool TryGetBoolField(const char* n, bool& out) const { auto v = At(n, FJsonValueStub::Bool); if (v) out = v->b; return !!v; }
	bool TryGetNumberField(const char* n, double& out) const { auto v = At(n, FJsonValueStub::Num); if (v) out = v->n; return !!v; }
	bool TryGetStringField(const char* n, FString& out) const { auto v = At(n, FJsonValueStub::Str); if (v) out = FString(v->s.c_str()); return !!v; }
	void SetBoolField(const char* n, bool b) { FJsonValueStub v; v.k = FJsonValueStub::Bool; v.b = b; f[n] = v; }
	void SetStringField(const char* n, const FString& s) { FJsonValueStub v; v.k = FJsonValueStub::Str; v.s = s.s; f[n] = v; }
	void SetObjectField(const char* n, const TSharedPtr<FJsonObject>& o) { FJsonValueStub v; v.k = FJsonValueStub::Obj; v.o = o; f[n] = v; }
	void RemoveField(const char* n) { f.erase(n); }
};
template <class T> TSharedPtr<T> MakeShared() { return TSharedPtr<T>(std::make_shared<T>()); }
inline void JsonSpace(const char*& p) { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; }
inline bool JsonString(const char*& p, std::string& out) { if (*p++ != '"') return false; while (*p && *p != '"') { if (*p == '\\') out += *p++; out += *p++; } return *p++ == '"'; }
inline bool JsonRead(const char*& p, FJsonValueStub& v)
{
	JsonSpace(p);
	if (*p == '{') { p++; v.k = FJsonValueStub::Obj; v.o = MakeShared<FJsonObject>(); for (JsonSpace(p); *p != '}'; JsonSpace(p)) { std::string key; if (!JsonString(p, key)) return false; JsonSpace(p); if (*p++ != ':') return false; if (!JsonRead(p, v.o->f[key])) return false; JsonSpace(p); if (*p == ',') p++; else if (*p != '}') return false; } p++; return true; }
	if (*p == '[') { p++; v.k = FJsonValueStub::Arr; for (JsonSpace(p); *p != ']'; JsonSpace(p)) { v.a.emplace_back(); if (!JsonRead(p, v.a.back())) return false; JsonSpace(p); if (*p == ',') p++; else if (*p != ']') return false; } p++; return true; }
	if (*p == '"') { v.k = FJsonValueStub::Str; return JsonString(p, v.s); }
	const std::string r(p); if (r.rfind("true", 0) == 0) { v.k = FJsonValueStub::Bool; v.b = true; p += 4; return true; } if (r.rfind("false", 0) == 0) { v.k = FJsonValueStub::Bool; p += 5; return true; } if (r.rfind("null", 0) == 0) { p += 4; return true; }
	char* end = nullptr; v.n = std::strtod(p, &end); v.k = FJsonValueStub::Num; const bool ok = end != p; p = end; return ok;
}
inline std::string JsonWrite(const FJsonValueStub& v)
{
	switch (v.k)
	{
	case FJsonValueStub::Bool: return v.b ? "true" : "false";
	case FJsonValueStub::Num: { char b[64]; std::snprintf(b, sizeof(b), "%.17g", v.n); return b; }
	case FJsonValueStub::Str: return "\"" + v.s + "\"";
	case FJsonValueStub::Arr: { std::string r = "["; for (auto& x : v.a) r += (r.size() > 1 ? "," : "") + JsonWrite(x); return r + "]"; }
	case FJsonValueStub::Obj: { std::string r = "{"; for (auto& [k, x] : v.o->f) r += (r.size() > 1 ? "," : "") + ("\"" + k + "\":") + JsonWrite(x); return r + "}"; }
	default: return "null";
	}
}
template <class C> struct TCondensedJsonPrintPolicy {};
struct FJsonWriterStub { FString* out; };
template <class C = TCHAR, class P = void> struct TJsonWriterFactory { static FJsonWriterStub Create(FString* s) { return {s}; } };
template <class C = TCHAR> struct TJsonReaderFactory { static FString Create(const FString& s) { return s; } };
struct FJsonSerializer
{
	static bool Deserialize(const FString& s, TSharedPtr<FJsonObject>& out) { const char* p = s.s.c_str(); FJsonValueStub v; if (!JsonRead(p, v) || v.k != FJsonValueStub::Obj) return false; out = v.o; return true; }
	static void Serialize(const TSharedPtr<FJsonObject>& o, const FJsonWriterStub& w) { FJsonValueStub v; v.k = FJsonValueStub::Obj; v.o = o; *w.out = FString(JsonWrite(v).c_str()); }
};

// ── strona (CEF) i otoczenie Ready() ──
/** To, co NAPRAWDĘ dotarło do strony. Martwy renderer przyjmuje ExecuteJavascript i gubi je bez błędu. */
inline std::vector<std::string> GDelivered;
template <class T> struct TArray : std::vector<T>
{
	void Add(const T& v) { this->push_back(v); } void Reset() { this->clear(); }
};
struct FIntPoint { int X = 1920, Y = 1200; };
struct IFileManager { static IFileManager& Get() { static IFileManager m; return m; } void FindFiles(TArray<FString>&, const char*, bool, bool) {} };
struct FPathStub { FString operator/(const char*) const { return "x"; } };
struct FPaths { static FPathStub ProjectContentDir() { return {}; } static FString GetBaseFilename(const FString& f) { return f; } };
inline bool IsRHIDeviceNVIDIA() { return true; }
inline FString GRHIAdapterName = "RTX 5070"; inline bool GRHIDeviceIsIntegrated = false;

struct ADriftCar
{
	std::vector<std::string> said;
	void Say(const char* kind, const FString& t) { said.push_back(std::string(kind) + ":" + t.s); }
	bool bAlive = true, bPause = false, bTold = false; int again = 0, applied = 0;
	void Pause(bool b) { bPause = b; } void Again() { again++; } FString ResultJson(bool) { return "{}"; }
	template <class T> void Apply(const T&) { applied++; }
	bool bWarmUp = false; int warmUps = 0, expectAtStart = -1, expectAtEnd = -1, appliedAtStart = -1;
	void WarmUp(bool b) { if (b == bWarmUp) return; bWarmUp = b; if (b) { warmUps++; expectAtStart = GExpectCalls; appliedAtStart = applied; } else expectAtEnd = GExpectCalls; }
};
struct ADriftGarage { bool bAlive = true; void Blur(double) {} };
struct FDriftGrade { static void Sharpen(double) {} static inline bool bDepth = false, bLens = false; static inline double Blur = 0; };
namespace drift { struct Sound { void Volumes(double, double, double) {} }; }
struct SWebBrowser
{
	bool bRendererAlive = true;
	void ExecuteJavascript(const FString& s) { if (bRendererAlive) GDelivered.push_back(s.s); }
	template <class T> void BindUObject(const char*, T*) {} void LoadURL(const FString&) {}
};
struct SDriftSplash { void Retry() {} };
