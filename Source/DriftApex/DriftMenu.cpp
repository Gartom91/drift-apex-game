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
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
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
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
TMap<FString, FString> UDriftMenu::Words; bool UDriftMenu::bKana = false;
/** Klawiatura i pad trafiają tu przed resztą silnika, więc menu działa tak samo bez względu na to, co ma fokus. */
class FDriftKeys : public IInputProcessor
{
public:
	explicit FDriftKeys(UDriftMenu* M) : Menu(M) {}
	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override { return Menu.IsValid() && Menu->Key(E.GetKey(), E.IsRepeat(), E.IsAltDown()); }
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) override { if (!Menu.IsValid() || !Menu->Shown()) return false; if (E.GetKey() == EKeys::Gamepad_LeftX) X = E.GetAnalogValue(); else if (E.GetKey() == EKeys::Gamepad_LeftY) Y = E.GetAnalogValue(); else return true; Menu->Stick(X, Y); return true; }
	virtual const TCHAR* GetDebugName() const override { return TEXT("DriftKeys"); }
private:
	TWeakObjectPtr<UDriftMenu> Menu; double X = 0, Y = 0;
};
static TSharedPtr<FJsonObject> Parse(const FString& S) { TSharedPtr<FJsonObject> J; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(S), J); if (!J) UE_LOG(LogDrift, Error, TEXT("Menu: niepoprawny opis %s"), *S.Left(200)); return J; }
static FLinearColor Hex(const FString& S) { return FLinearColor::FromSRGBColor(FColor::FromHex(S)); }
static FDriftLook LookOf(const TSharedPtr<FJsonObject>& J) { FDriftLook L; J->TryGetStringField(TEXT("car"), L.Car); J->TryGetStringField(TEXT("wing"), L.Wing); FString C; if (J->TryGetStringField(TEXT("color"), C)) L.Paint = Hex(C); J->TryGetNumberField(TEXT("rim"), L.Rim); J->TryGetNumberField(TEXT("rimColor"), L.RimColour); J->TryGetNumberField(TEXT("height"), L.Height); return L; }
UDriftMenu* UDriftMenu::Get(const UObject* Any) { const UWorld* W = Any ? Any->GetWorld() : nullptr; const UGameInstance* G = W ? W->GetGameInstance() : nullptr; UDriftMenu* M = G ? G->GetSubsystem<UDriftMenu>() : nullptr; return M && M->bOn ? M : nullptr; }
FString UDriftMenu::T(const FString& Pl) { const FString* W = Words.Find(Pl); return W ? *W : Pl; }
FString UDriftMenu::Profile() const { return FPaths::ProjectSavedDir() / (bTrial ? TEXT("proba.json") : TEXT("profil.json")); }
void UDriftMenu::Initialize(FSubsystemCollectionBase& C)
{
	Super::Initialize(C); const TCHAR* Cmd = FCommandLine::Get(); bOn = !IsRunningCommandlet() && FApp::CanEverRender(); for (const TCHAR* K : {TEXT("DriftBench="), TEXT("DriftTour="), TEXT("DriftTry="), TEXT("DriftRec="), TEXT("DriftCrash="), TEXT("DriftZoo="), TEXT("DriftTrack=")}) { FString V; if (FParse::Value(Cmd, K, V, false)) bOn = false; } for (const TCHAR* K : {TEXT("DriftCheck"), TEXT("DriftBot"), TEXT("DriftNoMenu")}) if (FParse::Param(Cmd, K)) bOn = false; if (!bOn) return;
	if (FString S; FParse::Value(Cmd, TEXT("DriftMenu="), S, false)) { TArray<FString> L; S.ParseIntoArray(L, TEXT("|")); for (const FString& Q : L) { FString A, B; if (Q.Split(TEXT(":"), &A, &B)) Cues.Add({FCString::Atod(*A), B}); } bTrial = true; if (!FParse::Param(Cmd, TEXT("DriftKeep"))) IFileManager::Get().Delete(*Profile(), false, false, true); }
	Keys = MakeShared<FDriftKeys>(this); FSlateApplication::Get().RegisterInputPreProcessor(Keys); Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDriftMenu::Frame));
}
void UDriftMenu::Deinitialize() { FTSTicker::GetCoreTicker().RemoveTicker(Tick); if (Keys && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Keys); if (Web) Web->UnbindUObject(TEXT("drift"), this); if (Root && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef()); Root.Reset(); Web.Reset(); Super::Deinitialize(); }
void UDriftMenu::Open()
{
	FString F = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Web/menu.html")); if (!FPaths::FileExists(F)) { UE_LOG(LogDrift, Error, TEXT("Brak pliku menu %s; najpierw uruchom Tools/menu.mjs"), *F); bOn = false; return; }
	F = TEXT("file:///") + F.Replace(TEXT("\\"), TEXT("/")).Replace(TEXT("%"), TEXT("%25")).Replace(TEXT(" "), TEXT("%20"));
	{ const double T0 = FPlatformTime::Seconds(); const bool bOk = FModuleManager::Get().LoadModule(TEXT("WebBrowser")) && IWebBrowserModule::Get().IsWebModuleAvailable(); UE_LOG(LogDrift, Display, TEXT("Menu: przeglądarka %s, %.0f ms"), bOk ? TEXT("gotowa") : TEXT("niedostępna"), (FPlatformTime::Seconds() - T0) * 1000); }
	SAssignNew(Web, SWebBrowser).InitialURL(F).ShowControls(false).ShowAddressBar(false).ShowErrorMessage(false).ShowInitialThrobber(false).SupportsTransparency(true).BackgroundColor(FColor(0, 0, 0, 0)).BrowserFrameRate(60).SupportsThumbMouseButtonNavigation(false)
		.OnBeforePopup_Lambda([](FString, FString) { return true; }).OnSuppressContextMenu_Lambda([] { return true; }).OnConsoleMessage_Lambda([](const FString& M, const FString& S, int32 L, EWebBrowserConsoleLogSeverity V) { if (V >= EWebBrowserConsoleLogSeverity::Error) { UE_LOG(LogDrift, Error, TEXT("Menu: %s (wiersz %d)"), *M.Left(400), L); } else { UE_LOG(LogDrift, Display, TEXT("Menu: %s"), *M.Left(400)); } })
		.OnBeforeNavigation_Lambda([F](const FString& U, const FWebNavigationRequest&) { return !U.StartsWith(F.Left(12)); });
	// Silnik tworzy obraz strony w wątku rysowania. Przy pierwszym uruchomieniu wątek ten ponad sekundę kompiluje shadery, a zmiana rozmiaru obrazu, którego jeszcze nie ma, na stałe go kasuje i menu zostaje czarne.
	FlushRenderingCommands();
	Web->BindUObject(TEXT("drift"), this); SAssignNew(Root, SOverlay)
		+ SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength_Lambda([this] { return bFull && bScene ? 14.f : 0.f; }).Visibility_Lambda([this] { return bFull && bScene ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })]
		+ SOverlay::Slot()[SNew(SDriftSplash).Visibility_Lambda([this] { return BootAt > 0 && FPlatformTime::Seconds() - BootAt > .5 ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })] // zanim strona narysuje ekran ładowania, za nią widać pusty garaż
		+ SOverlay::Slot()[Web.ToSharedRef()];
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), 20); Show(true);
}
void UDriftMenu::Js(const FString& Code) { if (Web && bReady) Web->ExecuteJavascript(TEXT("try{") + Code + TEXT("}catch(e){console.error(String(e&&e.stack||e))}")); else Late.Add(Code); }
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
	bShown = bShow; if (!bShow) bFull = false; if (Root) Root->SetVisibility(bShow ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed); APlayerController* P = GetGameInstance()->GetFirstLocalPlayerController(); if (!P) return; P->SetShowMouseCursor(bShow); P->bEnableClickEvents = false;
	if (bShow) { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); if (Web) M.SetWidgetToFocus(Web); P->SetInputMode(M); } else { P->SetInputMode(FInputModeGameOnly()); FSlateApplication::Get().SetAllUserFocusToGameViewport(); } P->FlushPressedKeys();
}
void UDriftMenu::Ready()
{
	bReady = true; FString Prof; const bool bHas = FFileHelper::LoadFileToString(Prof, *Profile()); if (bHas) { TSharedPtr<FJsonObject> J; if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Prof), J) || !J) { UE_LOG(LogDrift, Error, TEXT("Zapis gry jest uszkodzony; kopia zostaje w profil-uszkodzony.json")); IFileManager::Get().Move(*(Profile().Replace(TEXT("profil.json"), TEXT("profil-uszkodzony.json"))), *Profile()); Prof.Reset(); } }
	TArray<FString> Files; IFileManager::Get().FindFiles(Files, *(FPaths::ProjectContentDir() / TEXT("Drift/*.dat")), true, false); FString Tracks; for (const FString& F : Files) Tracks += (Tracks.IsEmpty() ? TEXT("") : TEXT(",")) + Quote(FPaths::GetBaseFilename(F)); const FIntPoint S = Seen = Size(); const bool bDlss = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable")) && IsRHIDeviceNVIDIA() && GRHISupportsRayTracing, bFg = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.Enable")) != nullptr;
	Js(FString::Printf(TEXT("DA.boot({save:%s,langs:[%s],gpu:%s,weak:%d,w:%d,h:%d,hz:%d,dlss:%s,fg:%s,fgMax:%d,fgOn:%d,tracks:[%s]})"), Prof.IsEmpty() ? TEXT("null") : *Prof, *Quote(FPlatformMisc::GetDefaultLanguage()), *Quote(GRHIAdapterName), GRHIDeviceIsIntegrated ? 1 : 0, S.X, S.Y, Hz(), bDlss ? TEXT("true") : TEXT("false"), bDlss && bFg ? TEXT("true") : TEXT("false"), GRHIAdapterName.Contains(TEXT("RTX 50")) ? 3 : 1, FDriftQuality::FrameGen() ? 1 : 0, *Tracks)); bBooted = true; BootAt = FPlatformTime::Seconds();
	for (const FString& Q : Late) Js(Q); Late.Reset(); if (bScene) SceneReady();
}
void UDriftMenu::Exit() { FPlatformMisc::RequestExit(false); }
void UDriftMenu::Fullscreen() { GEngine->Exec(GetWorld(), TEXT("togglefullscreen")); }
void UDriftMenu::Save(const FString& Json) { const FString F = Profile(); FFileHelper::SaveStringToFile(Json, *(F + TEXT(".nowy")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) && IFileManager::Get().Move(*F, *(F + TEXT(".nowy")), true); }
void UDriftMenu::Strings(const FString& Json) { Words.Reset(); bKana = Json.FindLastCharByPredicate([](TCHAR C) { return C >= 0x3040 && C <= 0x30FF; }) != INDEX_NONE; if (const TSharedPtr<FJsonObject> J = Parse(Json)) for (const auto& P : J->Values) { FString V; if (P.Value->TryGetString(V)) Words.Add(FString(P.Key), V); } }
void UDriftMenu::Sound(const FString& Name) { if (Audio) Audio->Ui(TCHAR_TO_UTF8(*Name)); }
void UDriftMenu::Screen(const FString& Name, bool bF) { bFull = bF; if (Name.IsEmpty() && bRace && bScene && !bPaused) Show(false); }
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
void UDriftMenu::Restart() { bPaused = false; if (Car.IsValid()) { Car->Pause(false); Car->Again(); } Show(false); }
void UDriftMenu::Failed() { bRace = false; Js(TEXT("DA.failed()")); TravelIn = .25; }
void UDriftMenu::Resume() { bPaused = false; if (Car.IsValid()) Car->Pause(false); Show(false); }
void UDriftMenu::Quit() { bRace = false; bPaused = false; Js(TEXT("DA.ui.loading(true,'DRIFT // APEX','Ręczny. Kontra. Gaz.')")); TravelIn = .25; }
void UDriftMenu::Pause() { if (!bRace || !bScene || bPaused || bShown || !Car.IsValid()) return; bPaused = true; Car->Pause(true); Show(true); Js(FString::Printf(TEXT("DA.paused_(%s)"), *Car->ResultJson(false))); }
void UDriftMenu::Finish(const FString& R) { Show(true); Js(FString::Printf(TEXT("DA.finish(%s)"), *R)); }
void UDriftMenu::Changed(const FString& J) { Js(FString::Printf(TEXT("DA.changed(%s)"), *J)); }
void UDriftMenu::Progress(double P, const TCHAR* What) { Js(FString::Printf(TEXT("DA.progress(%.3f,%s)"), P, *Quote(What))); }
void UDriftMenu::SceneReady() { bScene = true; if (!bBooted) return; Js(TEXT("DA.loaded()")); if (bRace) Show(false); else Show(true); Apply(); }
bool UDriftMenu::Frame(float Dt)
{
	if (!GEngine || !GEngine->GameViewport || !GetWorld()) return true; if (!Web && bOn) Open(); if (!Web) return true; if (TravelIn >= 0 && (TravelIn -= FApp::GetDeltaTime()) < 0) Travel();
	if (const FIntPoint S = Size(); bBooted && S != Seen && S.X > 200) { Seen = S; Js(FString::Printf(TEXT("DA.resize(%d,%d,%d)"), S.X, S.Y, Hz())); }
	// pad: przytrzymana gałka przeskakuje najpierw po 0,35 s, potem co 0,12 s
	if (bShown && !Held.IsZero() && FPlatformTime::Seconds() > StickAt) { StickAt = FPlatformTime::Seconds() + .12; Js(FString::Printf(TEXT("DA.action('%s')"), Held.X > 0 ? TEXT("right") : Held.X < 0 ? TEXT("left") : Held.Y > 0 ? TEXT("up") : TEXT("down"))); }
	if (FSlateApplication::IsInitialized()) for (auto It = PadSim.CreateIterator(); It; ++It) { const float V = It.Value(); FSlateApplication::Get().OnControllerAnalog(It.Key(), IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser(), IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), V); if (V == 0) It.RemoveCurrent(); }
	if (bBooted && Cues.Num() && (bScene || Cues[0].Code.StartsWith(TEXT("!")))) { CueT += FApp::GetDeltaTime(); Frames.Add(FApp::GetDeltaTime()); while (Cues.Num() && CueT >= Cues[0].At) { const FString Q = Cues[0].Code.Replace(TEXT("!"), TEXT("")); Cues.RemoveAt(0); Cue(Q); } }
	return true;
}
void UDriftMenu::Cue(const FString& Q)
{
	UE_LOG(LogDrift, Display, TEXT("Próba menu %.1f s: %s"), CueT, *Q);
	if (Q.StartsWith(TEXT("zdjecie "))) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Bench") / Q.Mid(8) + TEXT(".png"), true, false);
	else if (Q.StartsWith(TEXT("klawisz "))) Key(FKey(*Q.Mid(8)), false, false); else if (Q == TEXT("koniec")) Exit(); else if (Q.StartsWith(TEXT("silnik "))) GEngine->Exec(GetWorld(), *Q.Mid(7));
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
bool UDriftMenu::Key(const FKey& K, bool bRepeat, bool bAlt)
{
	if (!bOn || !Web) return false; if (K == EKeys::F11 || (bAlt && K == EKeys::Enter)) { if (!bRepeat) Fullscreen(); return true; } if (bAlt) return false; if (K == EKeys::F && !bShown) { if (!bRepeat) Js(TEXT("DA.save.settings.fps=!DA.save.settings.fps;DA.applySettings();DA.persist()")); return true; }
	if (!bShown) { if ((K == EKeys::Escape || K == EKeys::Gamepad_Special_Right) && !bRepeat) { Pause(); return true; } return false; }
	static const TMap<FKey, const TCHAR*> Map = {{EKeys::Up, TEXT("up")}, {EKeys::Down, TEXT("down")}, {EKeys::Left, TEXT("left")}, {EKeys::Right, TEXT("right")}, {EKeys::W, TEXT("up")}, {EKeys::S, TEXT("down")}, {EKeys::A, TEXT("left")}, {EKeys::D, TEXT("right")}, {EKeys::Enter, TEXT("ok")}, {EKeys::SpaceBar, TEXT("ok")}, {EKeys::Escape, TEXT("back")}, {EKeys::BackSpace, TEXT("back")},
		{EKeys::Gamepad_DPad_Up, TEXT("up")}, {EKeys::Gamepad_DPad_Down, TEXT("down")}, {EKeys::Gamepad_DPad_Left, TEXT("left")}, {EKeys::Gamepad_DPad_Right, TEXT("right")}, {EKeys::Gamepad_FaceButton_Bottom, TEXT("ok")}, {EKeys::Gamepad_FaceButton_Right, TEXT("back")}, {EKeys::Gamepad_Special_Right, TEXT("back")}};
	const TCHAR* const* A = Map.Find(K); if (A && bScene && !(bRepeat && (*A == FString(TEXT("ok")) || *A == FString(TEXT("back"))))) Js(FString::Printf(TEXT("DA.action('%s')"), *A)); return !K.IsMouseButton();
}
