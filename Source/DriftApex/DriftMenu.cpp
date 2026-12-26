#include "DriftMenu.h"
#include "DriftGrade.h"
#include "DriftQuality.h"
#include "Drift/Sound.h"
#include "DriftCar.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "DriftGarage.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "PipelineStateCache.h"
#include "RHI.h"
#include "RenderCore.h"
#include "DynamicRHI.h"
#include "IWebBrowserWindow.h"
#include "SWebBrowser.h"
#include "DriftSplash.h"
#include "RenderingThread.h"
#include "WebBrowserModule.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#else
#include <cstdio>
#endif
TMap<FString, FString> UDriftMenu::Words; bool UDriftMenu::bKana = false; bool UDriftMenu::bPad = false;
static bool IsViewportCenter(const FVector2D& Pos)
{
	if (!GEngine || !GEngine->GameViewport) return false;
	const TSharedPtr<SViewport> Vp = GEngine->GameViewport->GetGameViewportWidget();
	if (!Vp.IsValid()) return false;
	const FGeometry& G = Vp->GetCachedGeometry();
	const FVector2D Size = G.GetLocalSize();
	if (Size.X <= 0. || Size.Y <= 0.) return false;
	const FVector2D Center = G.LocalToAbsolute(Size * .5);
	return FVector2D::DistSquared(Pos, Center) <= 4.;
}
/** Klawiatura i pad trafiają tu przed resztą silnika, więc menu działa tak samo bez względu na to, co ma fokus. */
class FDriftKeys : public IInputProcessor
{
public:
	explicit FDriftKeys(UDriftMenu* M) : Menu(M) {}
	void ResetMouse(double IgnoreFor) { bHaveMouse = false; MouseMoves = 0; MouseIgnoreTill = FMath::Max(MouseIgnoreTill, FPlatformTime::Seconds() + IgnoreFor); }
	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override { if (!Menu.IsValid()) return false; const FKey K = E.GetKey(); if (K.IsGamepadKey()) Menu->SetPad(true); else if (!K.IsMouseButton()) Menu->SetPad(false); return Menu->Key(K, E.IsRepeat(), E.IsAltDown()); }
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { if (Menu.IsValid()) Menu->SetPad(false); return false; }
	virtual bool HandleMouseMoveEvent(FSlateApplication& App, const FPointerEvent& E) override
	{
		if (!Menu.IsValid() || !UDriftMenu::bPad || !Menu->Shown() || E.IsTouchEvent() || !App.IsActive()) { bHaveMouse = false; MouseMoves = 0; return false; }
		const double Now = FPlatformTime::Seconds();
		if (Now < MouseIgnoreTill) { bHaveMouse = false; MouseMoves = 0; return false; }
		const FVector2D Pos = E.GetScreenSpacePosition(), Delta = E.GetCursorDelta();
		const double Step = Delta.Size();
		if (!FMath::IsFinite(Pos.X) || !FMath::IsFinite(Pos.Y) || !FMath::IsFinite(Step) || Step < 2.) return false;
		// pierwszy ruch po przerwie, duży pojedynczy skok lub trafienie w środek okna (centrowanie kursora) tylko ustawiają punkt odniesienia
		if (!bHaveMouse || Now - MouseStreakAt > .35 || Step > 160. || IsViewportCenter(Pos)) { MouseAnchor = Pos; MouseStreakAt = Now; MouseMoves = 0; bHaveMouse = true; return false; }
		MouseStreakAt = Now;
		if (++MouseMoves >= 2 && FVector2D::DistSquared(Pos, MouseAnchor) >= 24. * 24.) { Menu->SetPad(false); bHaveMouse = false; MouseMoves = 0; }
		return false;
	}
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) override { if (!Menu.IsValid()) return false; const FKey K = E.GetKey(); const float V = E.GetAnalogValue(); if (K.IsGamepadKey() && FMath::Abs(V) > .2f) Menu->SetPad(true); if (!Menu->Shown()) return false; if (K == EKeys::Gamepad_LeftX) { X = V; Menu->Stick(X, Y); } else if (K == EKeys::Gamepad_LeftY) { Y = V; Menu->Stick(X, Y); } else if (K == EKeys::Gamepad_RightX) Menu->Turn(V); return true; }
	virtual const TCHAR* GetDebugName() const override { return TEXT("DriftKeys"); }
private:
	TWeakObjectPtr<UDriftMenu> Menu; double X = 0, Y = 0;
	bool bHaveMouse = false; FVector2D MouseAnchor = FVector2D::ZeroVector; double MouseStreakAt = 0, MouseIgnoreTill = 0; int32 MouseMoves = 0;
};
static TSharedPtr<FJsonObject> Parse(const FString& S) { TSharedPtr<FJsonObject> J; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S), J); if (!J) UE_LOG(LogDrift, Error, TEXT("Menu: niepoprawny opis %s"), *S.Left(200)); return J; }
static FLinearColor Hex(const FString& S) { return FLinearColor::FromSRGBColor(FColor::FromHex(S)); }
static FDriftLook LookOf(const TSharedPtr<FJsonObject>& J) { FDriftLook L; J->TryGetStringField(TEXT("car"), L.Car); J->TryGetStringField(TEXT("wing"), L.Wing); FString C; if (J->TryGetStringField(TEXT("color"), C)) L.Paint = Hex(C); J->TryGetNumberField(TEXT("rim"), L.Rim); J->TryGetNumberField(TEXT("rimColor"), L.RimColour); J->TryGetNumberField(TEXT("height"), L.Height); return L; }
UDriftMenu* UDriftMenu::Get(const UObject* Any) { const UWorld* W = Any ? Any->GetWorld() : nullptr; const UGameInstance* G = W ? W->GetGameInstance() : nullptr; UDriftMenu* M = G ? G->GetSubsystem<UDriftMenu>() : nullptr; return M && M->bOn ? M : nullptr; }
FString UDriftMenu::T(const FString& Pl) { const FString* W = Words.Find(Pl); return W ? *W : Pl; }
FString UDriftMenu::Profile() const
{
	if (bTrial)
	{
		FString Dir = FPaths::ProjectSavedDir();
		FString UserDir;
		if (!FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir, false) || UserDir.IsEmpty())
			Dir = Dir / TEXT("MenuTrials") / TrialId.ToString(EGuidFormats::Digits);
		return FPaths::ConvertRelativePathToFull(Dir / TEXT("proba.json"));
	}
	const FString Local = FPlatformProcess::UserSettingsDir();
	if (Local.IsEmpty()) return FString();
	return FPaths::ConvertRelativePathToFull(Local / TEXT("DriftApex/Saved/profil.json"));
}

static bool IsProfile(const FString& Text)
{
	TSharedPtr<FJsonObject> J;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return false;
	const TArray<TSharedPtr<FJsonValue>>* Owned = nullptr;
	if (!J->HasTypedField<EJson::Number>(TEXT("credits")) || !J->HasTypedField<EJson::String>(TEXT("car")) ||
		!J->TryGetArrayField(TEXT("owned"), Owned) || !Owned || Owned->IsEmpty()) return false;
	for (const auto& Car : *Owned) if (Car->Type != EJson::String) return false;
	for (const TCHAR* Key : {TEXT("records"), TEXT("medals"), TEXT("settings"), TEXT("tunes")})
		if (J->HasField(Key) && !J->HasTypedField<EJson::Object>(Key)) return false;
	return true;
}

// Klucz liczbowy porównuje major, minor i patch w tej kolejności. Najstarsze paczki mogły pomijać patch.
static TOptional<uint64> ProfileReleaseVersion(const FString& Version)
{
	TArray<FString> Parts;
	Version.ParseIntoArray(Parts, TEXT("."), false);
	if (Parts.Num() < 2 || Parts.Num() > 3) return {};
	uint64 Key = 0;
	for (const FString& Part : Parts)
	{
		if (Part.IsEmpty() || Part.Len() > 5) return {};
		for (const TCHAR Digit : Part)
			if (Digit < '0' || Digit > '9') return {};
		const int32 Number = FCString::Atoi(*Part);
		if (Number > MAX_uint16) return {};
		Key = (Key << 16) | static_cast<uint64>(Number);
	}
	return Parts.Num() == 2 ? Key << 16 : Key;
}

static void AddPreviousReleaseProfiles(const FString& ProjectDir, TArray<FString>& Paths)
{
	FString Version;
	if (!GConfig || !GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni)) return;
	const TOptional<uint64> Current = ProfileReleaseVersion(Version);
	if (!Current) return;

	const FString Install = FPaths::GetPath(ProjectDir);
	const FString Parent = FPaths::GetPath(Install);
	const FString Prefix = TEXT("DRIFT-APEX-");
	const FString Suffix = TEXT("-beta");
	IFileManager& Files = IFileManager::Get();
	TArray<FString> Dirs;
	Files.FindFiles(Dirs, *(Parent / (Prefix + TEXT("*") + Suffix)), false, true);
	struct FCandidate { uint64 Version; FDateTime Modified; FString Path; };
	TArray<FCandidate> Candidates;
	for (const FString& Dir : Dirs)
	{
		FString Name = Dir;
		if (!Name.RemoveFromStart(Prefix) || !Name.RemoveFromEnd(Suffix)) continue;
		const TOptional<uint64> Older = ProfileReleaseVersion(Name);
		if (!Older || Older.GetValue() >= Current.GetValue()) continue;
		const FString Package = Parent / Dir;
		if (FPaths::IsSamePath(Package, Install)) continue;
		FString Path = Package / TEXT("DriftApex/Saved/profil.json");
		Candidates.Add({Older.GetValue(), Files.GetTimeStamp(*Path), MoveTemp(Path)});
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		if (A.Version != B.Version) return A.Version > B.Version;
		if (A.Modified != B.Modified) return A.Modified > B.Modified;
		return A.Path < B.Path;
	});
	for (const FCandidate& Candidate : Candidates) Paths.Add(Candidate.Path);
}

FString UDriftMenu::LoadProfile()
{
	ProfileOnDisk.Reset();
	ProfileWarningPath.Reset();
	bProfileBlocked = bProfileWarning = false;
	const FString Target = Profile();
	if (Target.IsEmpty())
	{
		UE_LOG(LogDrift, Error, TEXT("Nie można ustalić katalogu profilu użytkownika."));
		bProfileWarning = bProfileBlocked = true;
		return FString();
	}
	const bool bFreshTrial = bTrial && !bBooted && !FParse::Param(FCommandLine::Get(), TEXT("DriftKeep"));
	IFileManager& Files = IFileManager::Get();
	const auto Exists = [&](const FString& Path)
	{
		return Files.FileExists(*Path) || Files.DirectoryExists(*Path);
	};
	const auto Read = [&](const FString& Path, FString& Text)
	{
		if (FFileHelper::LoadFileToString(Text, *Path) && IsProfile(Text)) return true;
		UE_LOG(LogDrift, Warning, TEXT("Nie można wczytać profilu %s. Plik został zachowany."), *Path);
		Text.Reset();
		return false;
	};
	const auto ReadTarget = [&]()
	{
		FString Text;
		if (Read(Target, Text)) ProfileOnDisk = Text;
		else
		{
			ProfileWarningPath = Target;
			bProfileWarning = bProfileBlocked = true;
		}
		return bFreshTrial ? FString() : Text;
	};
	if (Exists(Target)) return ReadTarget();
	if (bTrial) return FString();

	FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	FPaths::NormalizeDirectoryName(ProjectDir);
	TArray<FString> LegacyPaths = {FPaths::ProjectSavedDir() / TEXT("profil.json"), ProjectDir / TEXT("Saved/profil.json")};
	AddPreviousReleaseProfiles(ProjectDir, LegacyPaths);
	FString FirstUnreadable;
	for (const FString& Legacy : LegacyPaths)
	{
		if (FPaths::IsSamePath(Legacy, Target) || !Exists(Legacy)) continue;
		FString Text;
		if (!Read(Legacy, Text))
		{
			if (FirstUnreadable.IsEmpty()) FirstUnreadable = Legacy;
			continue;
		}
		if (!Save(Text))
		{
			// Inna instancja mogła utworzyć zapis między sprawdzeniem celu i migracją.
			if (Exists(Target)) return ReadTarget();
			bProfileWarning = true;
			ProfileWarningPath = Legacy;
			UE_LOG(LogDrift, Warning, TEXT("Profil wczytano z %s. Nie udało się skopiować go do %s."), *Legacy, *Target);
		}
		return Text;
	}
	ProfileWarningPath = FirstUnreadable;
	bProfileWarning = bProfileBlocked = !FirstUnreadable.IsEmpty();
	return FString();
}
void UDriftMenu::Initialize(FSubsystemCollectionBase& C)
{
	Super::Initialize(C); const TCHAR* Cmd = FCommandLine::Get(); bOn = !IsRunningCommandlet() && FApp::CanEverRender(); for (const TCHAR* K : {TEXT("DriftBench="), TEXT("DriftTour="), TEXT("DriftTry="), TEXT("DriftRec="), TEXT("DriftCrash="), TEXT("DriftZoo="), TEXT("DriftTrack=")}) { FString V; if (FParse::Value(Cmd, K, V, false)) bOn = false; } for (const TCHAR* K : {TEXT("DriftCheck"), TEXT("DriftBot"), TEXT("DriftNoMenu")}) if (FParse::Param(Cmd, K)) bOn = false; if (!bOn) return;
	if (FString S; FParse::Value(Cmd, TEXT("DriftMenu="), S, false)) { TArray<FString> L; S.ParseIntoArray(L, TEXT("|")); for (const FString& Q : L) { FString A, B; if (Q.Split(TEXT(":"), &A, &B)) Cues.Add({FCString::Atod(*A), B}); } bTrial = true; }
	if (bTrial) TrialId = FGuid::NewGuid();
	Keys = MakeShared<FDriftKeys>(this); FSlateApplication::Get().RegisterInputPreProcessor(Keys); Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDriftMenu::Frame));
}
void UDriftMenu::Deinitialize()
{
	ResetLeave(false);
	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
		if (Viewport->OnWindowCloseRequested().IsBoundToObject(this)) Viewport->OnWindowCloseRequested().Unbind();
	FTSTicker::GetCoreTicker().RemoveTicker(Tick); if (Keys && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Keys); if (Splash) { Splash->Stop(); Splash.Reset(); } if (Web) Web->UnbindUObject(TEXT("drift"), this); if (Root && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef()); Root.Reset(); Web.Reset(); Super::Deinitialize();
}
void UDriftMenu::Open()
{
	FString F = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Web/menu.html")); if (!FPaths::FileExists(F)) { UE_LOG(LogDrift, Error, TEXT("Brak pliku menu %s; najpierw uruchom Tools/menu.mjs"), *F); bOn = false; return; }
	F = TEXT("file:///") + F.Replace(TEXT("\\"), TEXT("/")).Replace(TEXT("%"), TEXT("%25")).Replace(TEXT(" "), TEXT("%20"));
	{ const double T0 = FPlatformTime::Seconds(); const bool bOk = FModuleManager::Get().LoadModule(TEXT("WebBrowser")) && IWebBrowserModule::Get().IsWebModuleAvailable(); UE_LOG(LogDrift, Display, TEXT("Menu: przeglądarka %s, %.0f ms"), bOk ? TEXT("gotowa") : TEXT("niedostępna"), (FPlatformTime::Seconds() - T0) * 1000); }
	MenuUrl = F; OpenAt = FPlatformTime::Seconds(); MenuRetries = 0; bMenuFailed = false;
	SAssignNew(Web, SWebBrowser).InitialURL(F).ShowControls(false).ShowAddressBar(false).ShowErrorMessage(false).ShowInitialThrobber(false).SupportsTransparency(true).BackgroundColor(FColor(0, 0, 0, 0)).BrowserFrameRate(60).SupportsThumbMouseButtonNavigation(false)
		.OnLoadStarted_UObject(this, &UDriftMenu::PageLoading)
		.OnBeforePopup_Lambda([](FString, FString) { return true; }).OnSuppressContextMenu_Lambda([] { return true; }).OnConsoleMessage_Lambda([](const FString& M, const FString& S, int32 L, EWebBrowserConsoleLogSeverity V) { if (V >= EWebBrowserConsoleLogSeverity::Error) { UE_LOG(LogDrift, Error, TEXT("Menu: %s (wiersz %d)"), *M.Left(400), L); } else { UE_LOG(LogDrift, Display, TEXT("Menu: %s"), *M.Left(400)); } })
		.OnBeforeNavigation_Lambda([F](const FString& U, const FWebNavigationRequest&) { return !U.StartsWith(F.Left(12)); });
	// Silnik tworzy obraz strony w wątku rysowania. Przy pierwszym uruchomieniu wątek ten ponad sekundę kompiluje shadery, a zmiana rozmiaru obrazu, którego jeszcze nie ma, na stałe go kasuje i menu zostaje czarne.
	FlushRenderingCommands();
	Web->BindUObject(TEXT("drift"), this); SAssignNew(Root, SOverlay)
		+ SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength_Lambda([this] { return bFull && bScene ? 14.f : 0.f; }).Visibility_Lambda([this] { return bFull && bScene ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })]
		+ SOverlay::Slot()[SAssignNew(Splash, SDriftSplash).Visibility_Lambda([this] { return BootAt > 0 && FPlatformTime::Seconds() - BootAt > .5 ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })] // zanim strona narysuje ekran ładowania, za nią widać pusty garaż
		+ SOverlay::Slot()[Web.ToSharedRef()];
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), 20); Show(true);
	if (!GEngine->GameViewport->OnWindowCloseRequested().IsBound())
		GEngine->GameViewport->OnWindowCloseRequested().BindUObject(this, &UDriftMenu::WindowCloseRequested);
}
void UDriftMenu::Js(const FString& Code) { if (Web && bReady) Web->ExecuteJavascript(TEXT("try{") + Code + TEXT("}catch(e){console.error(String(e&&e.stack||e))}")); else if (!bBooted) Late.Add(Code); }
FString UDriftMenu::Quote(const FString& S) { return TEXT("\"") + S.ReplaceCharWithEscapedChar() + TEXT("\""); }
FIntPoint UDriftMenu::Size() const { FVector2D V(1920, 1200); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(V); return FIntPoint(FMath::RoundToInt(V.X), FMath::RoundToInt(V.Y)); }
int32 UDriftMenu::Hz()
{
#if PLATFORM_WINDOWS
	const TSharedPtr<SWindow> W = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr; const HWND H = W && W->GetNativeWindow() ? static_cast<HWND>(W->GetNativeWindow()->GetOSWindowHandle()) : nullptr; MONITORINFOEXW I; I.cbSize = sizeof(I); DEVMODEW D = {}; D.dmSize = sizeof(D);
	if (GetMonitorInfoW(MonitorFromWindow(H, MONITOR_DEFAULTTOPRIMARY), &I) && EnumDisplaySettingsW(I.szDevice, ENUM_CURRENT_SETTINGS, &D) && D.dmDisplayFrequency > 1) return D.dmDisplayFrequency;
#endif
	return 60;
}
void UDriftMenu::Show(bool bShow)
{
	bShown = bShow; if (!bShow) { bFull = false; RightX = 0; Held = FVector2D::ZeroVector; } if (Keys) Keys->ResetMouse(.25); if (Root) Root->SetVisibility(bShow ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed); APlayerController* P = GetGameInstance()->GetFirstLocalPlayerController(); if (!P) return; P->SetShowMouseCursor(bShow); P->bEnableClickEvents = false;
	if (bShow) { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); if (Web) M.SetWidgetToFocus(Web); P->SetInputMode(M); } else { P->SetInputMode(FInputModeGameOnly()); FSlateApplication::Get().SetAllUserFocusToGameViewport(); } P->FlushPressedKeys();
}
void UDriftMenu::PageLoading()
{
	bReady = false;
}

void UDriftMenu::Ready()
{
	if (bBooted)
	{
		ResetLeave(true);
		// Nowa strona nie ma stanu rozpoczętego przejazdu. Odtwórz menu w garażu.
		if (bRace)
		{
			bRace = bScene = bPaused = false;
			if (Car.IsValid()) Car->Pause(true);
			TravelIn = .25;
			Show(true);
		}
	}
	bReady = true;
	const FString Prof = LoadProfile();
	TArray<FString> Files; IFileManager::Get().FindFiles(Files, *(FPaths::ProjectContentDir() / TEXT("Drift/*.dat")), true, false); FString Tracks; for (const FString& F : Files) Tracks += (Tracks.IsEmpty() ? TEXT("") : TEXT(",")) + Quote(FPaths::GetBaseFilename(F)); const FIntPoint S = Seen = Size(); const bool bDlss = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable")) && IsRHIDeviceNVIDIA() && GRHISupportsRayTracing, bFg = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.Enable")) != nullptr;
	const TCHAR* Warning = !bProfileWarning ? TEXT("") : bProfileBlocked
		? TEXT("Nie można odczytać profilu. Plik zachowano, zapis jest zablokowany.")
		: TEXT("Nie udało się przenieść profilu. Oryginał zachowano.");
	Js(FString::Printf(TEXT("DA.boot({save:%s,langs:[%s],gpu:%s,weak:%d,w:%d,h:%d,hz:%d,dlss:%s,fg:%s,fgMax:%d,fgOn:%d,tracks:[%s],profileWarning:%s,profilePath:%s})"), Prof.IsEmpty() ? TEXT("null") : *Prof, *Quote(FPlatformMisc::GetDefaultLanguage()), *Quote(GRHIAdapterName), GRHIDeviceIsIntegrated ? 1 : 0, S.X, S.Y, Hz(), bDlss ? TEXT("true") : TEXT("false"), bDlss && bFg ? TEXT("true") : TEXT("false"), GRHIAdapterName.Contains(TEXT("RTX 50")) ? 3 : 1, FDriftQuality::FrameGen() ? 1 : 0, *Tracks, *Quote(Warning), *Quote(ProfileWarningPath))); bBooted = true; BootAt = FPlatformTime::Seconds();
	for (const FString& Q : Late) Js(Q); Late.Reset(); if (bScene) SceneReady();
	if (bPad) Js(TEXT("DA.ui.setPad(true)"));
}
void UDriftMenu::Fullscreen() { GEngine->Exec(GetWorld(), TEXT("togglefullscreen")); }
bool UDriftMenu::Save(const FString& Json)
{
	const FString Target = Profile();
	if (Target.IsEmpty() || bProfileBlocked || !IsProfile(Json)) return false;
#if PLATFORM_WINDOWS
	// Starsza sesja gry nie może podmienić profilu zapisanego przez nowszą.
	const FString MutexName = FString::Printf(TEXT("Local\\DriftApexProfileSave-%08x"), FCrc::StrCrc32(*Target.ToLower()));
	const HANDLE Mutex = CreateMutexW(nullptr, false, *MutexName);
	if (!Mutex) return false;
	ON_SCOPE_EXIT { CloseHandle(Mutex); };
	const DWORD Wait = WaitForSingleObject(Mutex, 100);
	if (Wait != WAIT_OBJECT_0 && Wait != WAIT_ABANDONED) return false;
	ON_SCOPE_EXIT { ReleaseMutex(Mutex); };
#endif
	IFileManager& Files = IFileManager::Get();
	FString Current;
	const bool bReplace = ProfileOnDisk.IsSet();
	if (bReplace && (!FFileHelper::LoadFileToString(Current, *Target) || !Current.Equals(ProfileOnDisk.GetValue(), ESearchCase::CaseSensitive)))
	{
		UE_LOG(LogDrift, Warning, TEXT("Profil zmienił się poza grą: %s"), *Target);
		return false;
	}
	if (bReplace && Current.Equals(Json, ESearchCase::CaseSensitive)) return true;
	const FString Temp = Target + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	bool bFlushed = false;
	if (Files.MakeDirectory(*FPaths::GetPath(Target), true))
	{
		IPlatformFile& Platform = FPlatformFileManager::Get().GetPlatformFile();
		const TUniquePtr<IFileHandle> File(Platform.OpenWrite(*Temp));
		const FTCHARToUTF8 Bytes(*Json);
		bFlushed = File && File->Write(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length()) && File->Flush(true);
	}
	bool bSaved = false;
	if (bFlushed)
	{
#if PLATFORM_WINDOWS
		const DWORD Flags = MOVEFILE_WRITE_THROUGH | (bReplace ? MOVEFILE_REPLACE_EXISTING : 0);
		bSaved = MoveFileExW(*Temp, *Target, Flags) != 0;
#else
		bSaved = bReplace ? std::rename(TCHAR_TO_UTF8(*Temp), TCHAR_TO_UTF8(*Target)) == 0 : Files.Move(*Target, *Temp, false);
#endif
	}
	if (bSaved) ProfileOnDisk = Json;
	else
	{
		Files.Delete(*Temp, false, false, true);
		UE_LOG(LogDrift, Warning, TEXT("Nie udało się zapisać profilu %s"), *Target);
	}
	return bSaved;
}

bool UDriftMenu::WindowCloseRequested()
{
	if (!bBooted) return true;
	Leave(true);
	return false;
}

void UDriftMenu::Leave(bool bExit)
{
	if (!bBooted || bLeaveDialog || (!bExit && !bRace)) return;
	if (bLeaving)
	{
		if (!bExit || bExitAfterSave) return;
		ResetLeave(true);
	}
	bLeaving = true;
	bExitAfterSave = bExit;
	LeaveRequest = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	LeaveDeadline = FPlatformTime::Seconds() + 2.5;
	LeaveTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDriftMenu::CheckLeaveTimeout));
	FString Live = TEXT("null");
	if (bRace && bScene && Car.IsValid())
	{
		if (!Car->bPause && !Car->bTold)
		{
			CarPausedForLeave = Car;
			Car->Pause(true);
		}
		if (Order.Mode == TEXT("free")) Live = Car->ResultJson(false);
	}
	if (bReady) Js(FString::Printf(TEXT("DA.leave(%s,%s,%s)"), *Quote(LeaveRequest), bExit ? TEXT("true") : TEXT("false"), *Live));
}

void UDriftMenu::ResetLeave(bool bResumeCar)
{
	FTSTicker::RemoveTicker(LeaveTick);
	LeaveTick.Reset();
	LeaveRequest.Reset();
	LeaveDeadline = 0;
	bLeaving = false;
	bExitAfterSave = false;
	if (bResumeCar && CarPausedForLeave.IsValid()) CarPausedForLeave->Pause(false);
	CarPausedForLeave.Reset();
}

void UDriftMenu::CancelLeave(const FString& Request)
{
	if (bLeaving && !bLeaveDialog && Request.Equals(LeaveRequest, ESearchCase::CaseSensitive)) ResetLeave(true);
}

bool UDriftMenu::ConfirmLeaveWithoutSave(const TCHAR* Message)
{
	TGuardValue<bool> InDialog(bLeaveDialog, true);
	const FString Text = T(Message);
#if PLATFORM_WINDOWS
	if (FApp::IsUnattended() || GIsRunningUnattendedScript) return false;
	if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
	{
		const TSharedPtr<SWindow> Window = Viewport->GetWindow();
		if (Window && Window->GetNativeWindow())
		{
			const HWND Owner = static_cast<HWND>(Window->GetNativeWindow()->GetOSWindowHandle());
			return MessageBoxW(Owner, *Text, TEXT("DRIFT // APEX"),
				MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST) == IDYES;
		}
	}
#endif
	return FMessageDialog::Open(EAppMsgType::YesNo, EAppReturnType::No, FText::FromString(Text)) == EAppReturnType::Yes;
}

bool UDriftMenu::CheckLeaveTimeout(float)
{
	if (bLeaveDialog || FPlatformTime::Seconds() < LeaveDeadline) return true;
	LeaveTick.Reset(); // Ticker sam usunie ten callback po zwróceniu false.
	const FString Request = LeaveRequest;
	if (bExitAfterSave && ConfirmLeaveWithoutSave(TEXT("Menu nie odpowiada. Czy wyjść bez zapisywania?")))
	{
		if (Request == LeaveRequest) CompleteLeave();
	}
	else if (Request == LeaveRequest)
	{
		ResetLeave(true);
		if (bReady) Js(FString::Printf(TEXT("DA.leaveCancelled(%s)"), *Quote(Request)));
	}
	return false;
}

bool UDriftMenu::LeaveSaved(const FString& Request, const FString& Json)
{
	if (!bLeaving || bLeaveDialog || !Request.Equals(LeaveRequest, ESearchCase::CaseSensitive) ||
		FPlatformTime::Seconds() >= LeaveDeadline) return false;
	const bool bProceed = Save(Json) || ConfirmLeaveWithoutSave(TEXT("Nie udało się zapisać profilu. Czy wyjść bez zapisywania?"));
	if (!Request.Equals(LeaveRequest, ESearchCase::CaseSensitive)) return false;
	if (bProceed) CompleteLeave();
	else ResetLeave(true);
	return bProceed;
}

void UDriftMenu::CompleteLeave()
{
	const bool bExit = bExitAfterSave;
	ResetLeave(false);
	if (bExit) FPlatformMisc::RequestExit(false);
	else
	{
		bRace = false;
		bPaused = false;
		Js(TEXT("DA.ui.loading(true,'DRIFT // APEX','Ręczny. Kontra. Gaz.')"));
		TravelIn = .25;
	}
}
void UDriftMenu::Strings(const FString& Json) { Words.Reset(); bKana = Json.FindLastCharByPredicate([](TCHAR C) { return C >= 0x3040 && C <= 0x30FF; }) != INDEX_NONE; if (const TSharedPtr<FJsonObject> J = Parse(Json)) for (const auto& P : J->Values) { FString V; if (P.Value->TryGetString(V)) Words.Add(FString(P.Key), V); } }
void UDriftMenu::Sound(const FString& Name) { if (Audio) Audio->Ui(TCHAR_TO_UTF8(*Name)); }
void UDriftMenu::Screen(const FString& Name, bool bF) { bFull = bF; if (bF) RightX = 0; if (Name.IsEmpty() && bRace && bScene && !bPaused) Show(false); }
void UDriftMenu::Garage(const FString& Json) { RoomLook = Json; if (Room.IsValid()) if (const TSharedPtr<FJsonObject> J = Parse(Json)) Room->Set(LookOf(J), J->GetStringField(TEXT("focus"))); }
void UDriftMenu::Attach(ADriftCar* C) { Car = C; }
void UDriftMenu::Attach(ADriftGarage* G) { Room = G; if (!RoomLook.IsEmpty()) Garage(FString(RoomLook)); }
void UDriftMenu::Drag(double Dx) { if (Room.IsValid()) Room->Drag(Dx); }
void UDriftMenu::Settings(const FString& Json)
{
	const TSharedPtr<FJsonObject> J = Parse(Json); if (!J) return; const auto N = [&J](const TCHAR* K, double D) { double V = D; bool B; if (!J->TryGetNumberField(K, V) && J->TryGetBoolField(K, B)) V = B; return V; }; J->TryGetStringField(TEXT("quality"), Opt.Quality); J->TryGetStringField(TEXT("up"), Opt.Up);
	Opt.Cam = N(TEXT("cam"), 4); Opt.Level = N(TEXT("level"), 1); Opt.Assist = N(TEXT("assist"), 1); Opt.Fg = N(TEXT("fg"), 0); Opt.Cap = N(TEXT("cap"), 0); Opt.Sharp = N(TEXT("sharp"), .5); Opt.Blur = N(TEXT("mblur"), .35); Opt.Engine = N(TEXT("vEngine"), .8); Opt.Fx = N(TEXT("vFx"), .8); Opt.Music = N(TEXT("vMusic"), .45); Opt.bRt = N(TEXT("rt"), 1) > 0; Opt.bDof = N(TEXT("dof"), 1) > 0; Opt.bLens = N(TEXT("lens"), 1) > 0; Opt.bPt = N(TEXT("pt"), 0) > 0; Opt.bShake = N(TEXT("shake"), 1) > 0; Opt.bAuto = N(TEXT("auto"), 1) > 0; Opt.bFps = N(TEXT("fps"), 0) > 0; Apply();
}
void UDriftMenu::Apply()
{
	const auto Cv = [](const TCHAR* N, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) if (C->GetFloat() != V) C->SetWithCurrentPriority(V); };
	FDriftQuality::Apply(Opt); FDriftGrade::Sharpen(Opt.Sharp); FDriftGrade::bDepth = Opt.bDof; FDriftGrade::bLens = Opt.bLens; FDriftGrade::Blur = Opt.Blur; Cv(TEXT("t.MaxFPS"), Opt.Cap); Cv(TEXT("r.MotionBlurQuality"), Opt.Blur > 0 ? 4 : 0);
	if (Audio) Audio->Volumes(Opt.Engine, Opt.Fx, Opt.Music); if (Car.IsValid()) Car->Apply(Opt); if (Room.IsValid()) Room->Blur(Opt.Blur);
}
void UDriftMenu::Start(const FString& Json)
{
	const TSharedPtr<FJsonObject> J = Parse(Json); if (!J) return; Order = FDriftRace(); J->TryGetStringField(TEXT("track"), Order.Track); J->TryGetStringField(TEXT("mode"), Order.Mode); J->TryGetStringField(TEXT("event"), Order.Event); J->TryGetNumberField(TEXT("level"), Order.Level); J->TryGetNumberField(TEXT("assist"), Order.Assist); J->TryGetNumberField(TEXT("damage"), Order.Damage); J->TryGetNumberField(TEXT("rivals"), Order.Rivals); J->TryGetNumberField(TEXT("diff"), Order.Diff); J->TryGetNumberField(TEXT("seed"), Order.Seed);
	const TSharedPtr<FJsonObject>*O = nullptr; if (J->TryGetObjectField(TEXT("look"), O)) { Order.Look = LookOf(*O); } J->TryGetStringField(TEXT("car"), Order.Look.Car);
	if (J->TryGetObjectField(TEXT("tune"), O)) { drift::Tune& U = Order.Tune; for (const auto& [K, V] : std::initializer_list<std::pair<const TCHAR*, double*>>{{TEXT("power"), &U.power}, {TEXT("grip"), &U.grip}, {TEXT("handbrake"), &U.handbrake}, {TEXT("diff"), &U.diff}, {TEXT("lock"), &U.lock}, {TEXT("height"), &U.height}, {TEXT("weight"), &U.weight}, {TEXT("brakes"), &U.brakes}, {TEXT("aero"), &U.aero}, {TEXT("stiff"), &U.stiff}, {TEXT("loose"), &U.loose}}) (*O)->TryGetNumberField(K, *V); }
	if (J->TryGetObjectField(TEXT("record"), O)) { (*O)->TryGetNumberField(TEXT("score"), Order.RecScore); (*O)->TryGetNumberField(TEXT("time"), Order.RecTime); const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if ((*O)->TryGetArrayField(TEXT("splits"), A)) for (const auto& V : *A) Order.RecSplits.Add(V->AsNumber()); }
	bRace = true; bPaused = false; TravelIn = .35; UE_LOG(LogDrift, Display, TEXT("Menu: start %s, %s, auto %s, poziom %d, rywale %d"), *Order.Track, *Order.Mode, *Order.Look.Car, Order.Level, Order.Rivals);
}
/** Nowa scena to nowy poziom silnika: stary świat znika w całości, a menu i muzyka działają dalej. */
void UDriftMenu::Travel() { bScene = false; bPaused = false; Car.Reset(); Room.Reset(); UGameplayStatics::OpenLevel(GetWorld(), TEXT("/Engine/Maps/Entry"), true); }
void UDriftMenu::Restart() { if (bLeaving || !bRace || !bScene) return; bPaused = false; if (Car.IsValid()) { Car->Pause(false); Car->Again(); } Show(false); }
void UDriftMenu::Failed() { bRace = false; Js(TEXT("DA.failed()")); TravelIn = .25; }
void UDriftMenu::Resume() { bPaused = false; if (Car.IsValid()) Car->Pause(false); Show(false); }
void UDriftMenu::Pause() { if (bLeaving || !bRace || !bScene || bPaused || bShown || !Car.IsValid()) return; bPaused = true; Car->Pause(true); Show(true); Js(TEXT("DA.pause()")); }
void UDriftMenu::CommitResult(const FString& R) { Js(FString::Printf(TEXT("DA.commitResult(%s)"), *R)); }
void UDriftMenu::Finish() { Show(true); Js(TEXT("DA.finish()")); }
void UDriftMenu::ResetRun() { Js(TEXT("DA.resetRun()")); }
void UDriftMenu::Changed(const FString& J) { Js(FString::Printf(TEXT("DA.changed(%s)"), *J)); }
void UDriftMenu::Progress(double P, const TCHAR* What) { Js(FString::Printf(TEXT("DA.progress(%.3f,%s)"), P, *Quote(What))); }
void UDriftMenu::SceneReady() { bScene = true; if (!bBooted) return; Js(TEXT("DA.loaded()")); if (bRace) Show(false); else Show(true); Apply(); }
bool UDriftMenu::Frame(float Dt)
{
	if (!GEngine || !GEngine->GameViewport || !GetWorld()) return true; if (!Web && bOn) Open(); if (!Web) return true; if (TravelIn >= 0 && (TravelIn -= FApp::GetDeltaTime()) < 0) Travel();
	if (BootAt > 0) bMenuFailed = false;
	if (Splash && BootAt > 0 && FPlatformTime::Seconds() - BootAt > .5) { Splash->Stop(); if (Root) Root->RemoveSlot(Splash.ToSharedRef()); Splash.Reset(); }
	if (Splash && BootAt == 0 && OpenAt > 0 && !bMenuFailed && FPlatformTime::Seconds() - OpenAt > 10.)
	{
		if (MenuRetries == 0 && Web && !MenuUrl.IsEmpty())
		{
			MenuRetries = 1; OpenAt = FPlatformTime::Seconds();
			UE_LOG(LogDrift, Warning, TEXT("Menu: strona nie wywołała Ready w 10 s, ponawiam wczytanie."));
			Web->BindUObject(TEXT("drift"), this); Web->LoadURL(MenuUrl);
		}
		else
		{
			bMenuFailed = true;
			UE_LOG(LogDrift, Error, TEXT("Menu: przeglądarka CEF nie wywołała Ready. Zatrzymano ekran ładowania."));
			const bool bPl = FPlatformMisc::GetDefaultLanguage().StartsWith(TEXT("pl"));
			Splash->Fail(bPl ? TEXT("Nie udało się uruchomić menu (przeglądarka nie odpowiada).") : TEXT("Could not start the menu (browser is not responding)."),
				bPl ? TEXT("Enter / R: ponów   |   Esc: zamknij") : TEXT("Enter / R: retry   |   Esc: close"));
		}
	}
	if (bBooted && bPadSent != bPad) { bPadSent = bPad; Js(FString::Printf(TEXT("DA.ui&&DA.ui.setPad&&DA.ui.setPad(%s)"), bPad ? TEXT("true") : TEXT("false"))); }
	if (const FIntPoint S = Size(); bBooted && S != Seen && S.X > 200) { Seen = S; Js(FString::Printf(TEXT("DA.resize(%d,%d,%d)"), S.X, S.Y, Hz())); }
	// pad: przytrzymana lewa gałka przewija menu, a prawa obraca auto w garażu
	if (bShown && !Held.IsZero() && FPlatformTime::Seconds() > StickAt) { StickAt = FPlatformTime::Seconds() + .12; Js(FString::Printf(TEXT("DA.action('%s')"), Held.X > 0 ? TEXT("right") : Held.X < 0 ? TEXT("left") : Held.Y > 0 ? TEXT("up") : TEXT("down"))); }
	if (bShown && !bRace && !bFull && bScene && Room.IsValid()) { const double Ax = FMath::Abs(RightX); if (Ax > .15) Room->Drag(FMath::Sign(RightX) * ((Ax - .15) / .85) * FMath::Min(FApp::GetDeltaTime(), .1) * 180.); }
	if (FSlateApplication::IsInitialized()) for (auto It = PadSim.CreateIterator(); It; ++It) { const float V = It.Value(); FSlateApplication::Get().OnControllerAnalog(It.Key(), IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser(), IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), V); if (V == 0) It.RemoveCurrent(); }
	if (bBooted && Cues.Num() && (bScene || Cues[0].Code.StartsWith(TEXT("!")))) { CueT += FApp::GetDeltaTime(); Frames.Add(FApp::GetDeltaTime()); while (Cues.Num() && CueT >= Cues[0].At) { const FString Q = Cues[0].Code.Replace(TEXT("!"), TEXT("")); Cues.RemoveAt(0); Cue(Q); } }
	return true;
}
void UDriftMenu::Cue(const FString& Q)
{
	UE_LOG(LogDrift, Display, TEXT("Próba menu %.1f s: %s"), CueT, *Q);
	if (Q.StartsWith(TEXT("zdjecie "))) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bench") / Q.Mid(8) + TEXT(".png"), true, false);
	else if (Q.StartsWith(TEXT("klawisz "))) Key(FKey(*Q.Mid(8)), false, false); else if (Q == TEXT("koniec")) Leave(true); else if (Q.StartsWith(TEXT("silnik "))) GEngine->Exec(GetWorld(), *Q.Mid(7));
	else if (Q.StartsWith(TEXT("pad ")))
	{
		// „pad Gamepad_LeftX -0.6” trzyma gałkę albo spust, „pad Gamepad_FaceButton_Bottom 1” wciska przycisk (0 puszcza); sygnał idzie tą samą drogą co z prawdziwego pada
		TArray<FString> P; Q.ParseIntoArray(P, TEXT(" ")); if (P.Num() < 3 || !FSlateApplication::IsInitialized()) return; const FKey K(*P[1]); const float V = FCString::Atof(*P[2]); FSlateApplication& S = FSlateApplication::Get(); const FPlatformUserId U = IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser();
		if (K.IsAxis1D()) PadSim.Add(K.GetFName(), V); else if (V > 0) S.OnControllerButtonPressed(K.GetFName(), U, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), false); else S.OnControllerButtonReleased(K.GetFName(), U, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), false);
	}
	else if (Q == TEXT("stan")) { if (Car.IsValid() && Car->GetRun()) UE_LOG(LogDrift, Display, TEXT("Stan: %s"), *Car->Line()); }
	else if (Q.StartsWith(TEXT("bot "))) { if (Car.IsValid()) Car->Bot(Q.EndsWith(TEXT("1"))); }
	else if (Q.StartsWith(TEXT("fps "))) { if (Frames.Num() > 10) { double S = 0; for (float F : Frames) S += F; Frames.Sort([](float A, float B) { return A > B; }); const int32 N = FMath::Max(1, Frames.Num() / 100); double W = 0; for (int32 I = 0; I < N; I++) W += Frames[I]; UE_LOG(LogDrift, Display, TEXT("FPS %s: średnio %.1f, najgorszy 1%% %.1f, klatek %d; ostatnia klatka: gra %.1f, render %.1f, RHI %.1f, karta %.1f ms"), *Q.Mid(4), Frames.Num() / S, N / W, Frames.Num(), FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); } Frames.Reset(); }
	else Js(Q);
}
void UDriftMenu::Stick(double X, double Y) { const double Ax = FMath::Abs(X), Ay = FMath::Abs(Y); const FVector2D D = FMath::Max(Ax, Ay) < .5 ? FVector2D::ZeroVector : Ax > Ay ? FVector2D(FMath::Sign(X), 0) : FVector2D(0, FMath::Sign(Y)); if (D == Held) return; Held = D; if (!D.IsZero()) { Js(FString::Printf(TEXT("DA.action('%s')"), D.X > 0 ? TEXT("right") : D.X < 0 ? TEXT("left") : D.Y > 0 ? TEXT("up") : TEXT("down"))); StickAt = FPlatformTime::Seconds() + .35; } }
void UDriftMenu::Turn(double X) { RightX = X; }
void UDriftMenu::SetPad(bool bNew) { bPad = bNew; if (bNew && Keys) Keys->ResetMouse(0.); }
bool UDriftMenu::Key(const FKey& K, bool bRepeat, bool bAlt)
{
	if (!bOn || !Web) return false; if (K == EKeys::F11 || (bAlt && K == EKeys::Enter)) { if (!bRepeat) Fullscreen(); return true; } if (bAlt) return false;
	if (bMenuFailed && !bBooted)
	{
		if (!bRepeat && (K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::R || K == EKeys::Gamepad_FaceButton_Bottom))
		{
			bMenuFailed = false; OpenAt = FPlatformTime::Seconds();
			if (Splash) Splash->Retry();
			Web->BindUObject(TEXT("drift"), this); if (!MenuUrl.IsEmpty()) Web->LoadURL(MenuUrl);
			return true;
		}
		if (!bRepeat && (K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right))
		{
			if (GEngine && GEngine->GameViewport) if (const TSharedPtr<SWindow> Win = GEngine->GameViewport->GetWindow()) Win->RequestDestroyWindow();
			return true;
		}
		return !K.IsMouseButton();
	}
	if (K == EKeys::F && !bShown) { if (!bRepeat) Js(TEXT("DA.save.settings.fps=!DA.save.settings.fps;DA.applySettings();DA.persist()")); return true; }
	if (!bShown) { if ((K == EKeys::Escape || K == EKeys::Gamepad_Special_Right) && !bRepeat) { Pause(); return true; } return false; }
	static const TMap<FKey, const TCHAR*> Map = {{EKeys::Up, TEXT("up")}, {EKeys::Down, TEXT("down")}, {EKeys::Left, TEXT("left")}, {EKeys::Right, TEXT("right")}, {EKeys::W, TEXT("up")}, {EKeys::S, TEXT("down")}, {EKeys::A, TEXT("left")}, {EKeys::D, TEXT("right")}, {EKeys::Enter, TEXT("ok")}, {EKeys::SpaceBar, TEXT("ok")}, {EKeys::Escape, TEXT("back")}, {EKeys::BackSpace, TEXT("back")},
		{EKeys::Gamepad_DPad_Up, TEXT("up")}, {EKeys::Gamepad_DPad_Down, TEXT("down")}, {EKeys::Gamepad_DPad_Left, TEXT("left")}, {EKeys::Gamepad_DPad_Right, TEXT("right")}, {EKeys::Gamepad_FaceButton_Bottom, TEXT("ok")}, {EKeys::Gamepad_FaceButton_Right, TEXT("back")}, {EKeys::Gamepad_Special_Right, TEXT("back")}};
	const TCHAR* const* A = Map.Find(K); if (A && bScene && !(bRepeat && (*A == FString(TEXT("ok")) || *A == FString(TEXT("back"))))) Js(FString::Printf(TEXT("DA.action('%s')"), *A)); return !K.IsMouseButton();
}
