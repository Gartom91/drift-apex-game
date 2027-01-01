#include "DriftCar.h"
#include "DriftGrade.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "DriftQuality.h"
#include "Async/Async.h"
#include "Rendering/MotionVectorSimulation.h"
#include "Engine/Engine.h"
#include "Serialization/JsonWriter.h"
#include "DriftHud.h"
#include "DriftMenu.h"
#include "DriftTrackActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "UObject/UObjectIterator.h"
#include "DriftSynth.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
using namespace drift;
ADriftCar::ADriftCar()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PrePhysics; Model = CreateDefaultSubobject<UDriftModel>(TEXT("Model")); RootComponent = Model;
	Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Cam->SetupAttachment(RootComponent); Cam->SetUsingAbsoluteLocation(true); Cam->SetUsingAbsoluteRotation(true); Cam->bConstrainAspectRatio = false;
}
/** Stawia auto w wybranym miejscu trasy, do zdjęć porównawczych. */
void ADriftCar::PlaceAt(double S, double D, double Turn, int32 Level)
{
	Ruts.Clear(); Simulation& M = Run->sim; if (Level >= 0) M.car.level = Level; M.Place(S, 0, D); if (M.car.body.on) M.Aim(M.car.yaw + Turn); else if (Turn != 0) { M.car.yaw += Turn; M.Update(0, Run->in); } View = M.view = M.Snap(); Acc = 0; Show(0); Camera(0, true);
}
void ADriftCar::StartReturnTest() { TestN = 0; TestT = 0; TestFrame = 0; }
void ADriftCar::ReturnTest(double Dt)
{
	// 9 miejsc, poziomy na zmianę: auto 5 m za krawędzią i obrócone, po 0,6 s klawisz R, potem 12 klatek od przestawienia
	if (TestN < 0 || TestN >= 9) return; Simulation& M = Run->sim; const double At = 300 + TestN * 440;
	if (TestT == 0) { const double Side = TestN % 2 ? -1 : 1; PlaceAt(At, Side * (M.path.At(At).hw + 5), Side * 1.2, TestN % 3); Returns = Run->returns; TestFrame = 0; } const bool bWait = TestT < 0.6; TestT += Dt; if (bWait && TestT >= 0.6) { const FVector F0 = Model->Shell->GetComponentTransform().GetUnitAxis(EAxis::X); UE_LOG(LogDrift, Display, TEXT("Powrót %d: przed powrotem auto względem drogi %.1f st., poza drogą %d"), TestN, std::fabs(wrapPi(std::atan2(-F0.Y, F0.X) - M.proj.h)) / kDeg, M.off ? 1 : 0); Run->Respawn(); } if (Run->returns == Returns) return;
	const FVector F = Model->Shell->GetComponentTransform().GetUnitAxis(EAxis::X), V = Cam->GetComponentTransform().GetUnitAxis(EAxis::X); const auto Yaw = [](const FVector& Q) { return std::atan2(-Q.Y, Q.X); }; const double Dy = std::fabs(wrapPi(Yaw(F) - M.proj.h)) / kDeg, Dc = std::fabs(wrapPi(Yaw(V) - M.proj.h)) / kDeg, Dp = std::fabs(std::asin(clampd(F.Z, -1, 1)) - M.pitch) / kDeg;
	if (TestFrame++ < 12) { TestWorst = std::max({TestWorst, Dy, Dp}); if (Dy > 0.5 || Dp > 0.5) UE_LOG(LogDrift, Display, TEXT("Powrót %d, poziom %d, s=%.0f, klatka %d: auto względem drogi %.3f st., pochylenie %.3f st., kamera %.3f st., prędkość %.2f, kierownica %.3f, poza drogą %d"), TestN, M.car.level, M.s, TestFrame, Dy, Dp, Dc, M.car.speed, M.car.steer, M.off ? 1 : 0); }
	else if (!Run->back.On()) { TestT = 0; if (++TestN == 9) UE_LOG(LogDrift, Display, TEXT("Powrót na drogę: 9 prób, największa odchyłka narysowanego auta w pierwszych 12 klatkach %.3f st."), TestWorst); }
}
static TAutoConsoleVariable<FString> CVarEye(TEXT("drift.Eye"), TEXT(""), TEXT("Stała kamera: s;d;h;s2;d2;h2;fov, a z literą a na początku punkty liczone od auta: przód;lewo;góra"));
static Mode ModeOf(const FString& M) { return M == TEXT("time") ? Mode::Time : M == TEXT("free") ? Mode::Free : M == TEXT("race") ? Mode::Race : M == TEXT("endless") ? Mode::Endless : Mode::Attack; }
static FLinearColor HexOf(const std::string& S) { return FLinearColor::FromSRGBColor(FColor::FromHex(UTF8_TO_TCHAR(S.c_str()))); }
bool ADriftCar::Setup(const FDriftRace& R, bool bBot)
{
	Order = R; TrackId = R.Track; CarId = R.Look.Car; bDamaged = R.Damage > 0; bMenu = UDriftMenu::Get(this) != nullptr; if (!Model->Dress(R.Look)) return false;
	if (!Cabin) { Cabin = NewObject<UDriftCabin>(this); Cabin->SetupAttachment(Model->Shell); Cabin->RegisterComponent(); FString Text; TSharedPtr<FJsonObject> J; FLinearColor Sky(.3f, .33f, .4f); const FString Bs = DriftBase(TrackId), Th = Bs == TEXT("frost") ? FString(TEXT("winter")) : Bs; if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Drift/sky_") + Th + TEXT(".json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J)) { const auto& A = J->GetArrayField(TEXT("haze")); Sky = FLinearColor(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()); } if (Cabin->Dress(Model, TrackOf(std::string(TCHAR_TO_UTF8(*TrackId))).theme, Sky)) Model->Eye = Cabin->Eye; }
	const std::string T(TCHAR_TO_UTF8(*TrackId)), K(TCHAR_TO_UTF8(*CarId)); const int32 Level = FMath::Clamp(R.Level, 0, int32(Levels().size()) - 1); const drift::Level& Lv = Levels()[Level]; const TrackDef& Def = TrackOf(T);
	if (Def.endless) { if (!Way || !Way->track) { UE_LOG(LogDrift, Error, TEXT("Brak drogi trasy bez końca %s"), *TrackId); return false; } Path.Reset(Way->track.release()); Ground = MakeUnique<drift::World>(*Path, Way); } else { Path = MakeUnique<drift::Track>(Def); Ground = MakeUnique<drift::World>(*Path); } Run = MakeUnique<drift::Run>(*Path, Ground.Get(), CarOf(K), R.Tune, Level, R.Assist < 0 ? Lv.assist : R.Assist, Def.mu); Run->auto_ = bBot; Run->hurt = bDamaged; Run->dmg.k = R.Damage > 1 ? Lv.hurt : 0; Run->mode = ModeOf(R.Mode); Run->score.zones = ZonesOf(*Path); Run->sim.Real(); if (!FParse::Param(FCommandLine::Get(), TEXT("DriftNoWind"))) { int32 Seed = bBot || FParse::Param(FCommandLine::Get(), TEXT("unattended")) ? 7 : FMath::Rand(); FParse::Value(FCommandLine::Get(), TEXT("DriftWind="), Seed); Air = MakeUnique<drift::Breeze>(BaseOf(Def.id), uint32(Seed)); Run->sim.breeze = Air.Get(); } Run->sim.puddles = nullptr; Hard.reset(); if (Def.theme.wet > .01 || Def.theme.cover.size()) { TArray<uint8> B; if (FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Drift/puddles.bin"))) && Water.Load(B.GetData(), B.Num())) { Water.Soften(); Water.wet = Def.theme.wet; Water.mud = BaseOf(Def.id) == "mud"; if (Def.theme.wet > .01 && Def.theme.cover != "snow") Run->sim.puddles = &Water; /* lód i twarde miejsca: na stałej trasie zawsze te same, w trybie bez końca inne przy każdej drodze */ if (Hard = Firm::Make(*Path, Way.get(), Way ? Way->seed : 20261224u); Hard) { Hard->noise = &Water; if (!FParse::Param(FCommandLine::Get(), TEXT("DriftNoFirm"))) Run->sim.firm = Hard.get(); UE_LOG(LogDrift, Display, TEXT("%s: %d miejsc"), Hard->ice ? TEXT("Lód na drodze") : TEXT("Twarde miejsca w błocie"), int32(Hard->spots.size())); } } else UE_LOG(LogDrift, Error, TEXT("Brak danych kałuż")); }
	Road = MakeUnique<drift::Scenery>(*Ground, Run->sim); Road->real = true; if (TArray<uint8> Hit; !FFileHelper::LoadFileToArray(Hit, *(FPaths::ProjectContentDir() / TEXT("Drift") / TrackId + TEXT(".hit"))) || ![&] { if (!Way) return Road->Load(Hit.GetData(), Hit.Num()); const std::vector<uint8> Own = Way->Hit(Hit.GetData(), size_t(Hit.Num())); return Road->Load(Own.data(), Own.size()); }()) { UE_LOG(LogDrift, Error, TEXT("Brak danych zderzeń trasy %s"), *TrackId); return false; } Run->Restart(); View = Run->sim.view; Ruts.Setup(GetWorld(), BaseOf(Path->def.id)); Ruts.Firm(Run->sim.firm); Ruts.Clear(); Washed();
	Run->score.onEvent = [this](const char* Kind, const std::string& Text, double Value) { Say(UTF8_TO_TCHAR(Kind), UTF8_TO_TCHAR(Text.c_str()), Value); };
	Best = R.RecScore; BestTime = R.RecTime; BestSplits = R.RecSplits; if (FString J; !bMenu && FFileHelper::LoadFileToString(J, *(FPaths::ProjectSavedDir() / TEXT("rekordy.json")))) { TSharedPtr<FJsonObject> O; const TSharedPtr<FJsonObject>* Q = nullptr; if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(J), O) && O && O->TryGetObjectField(TrackId + TEXT(":") + R.Mode, Q)) { (*Q)->TryGetNumberField(TEXT("score"), Best); (*Q)->TryGetNumberField(TEXT("time"), BestTime); const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if ((*Q)->TryGetArrayField(TEXT("splits"), A)) for (const auto& V : *A) BestSplits.Add(V->AsNumber()); } }
	// rywale: ta sama fizyka, inny kierowca; w karierze ich tempo zależy też od poziomu trudności
	for (int32 I = 0; I < R.Rivals; I++)
	{
		Field.push_back(std::make_unique<Rival>(I, R.Rivals, *Path, Def.mu, R.Diff, K, R.Tune.power, R.Seed, R.Event.IsEmpty() ? 1 : Lv.rival, bDamaged ? Run->dmg.k : -1 /* te same kary co u gracza; w oryginale 40% */)); if (Run->sim.car.body.on) Field.back()->Enter(*Ground, *Road, Run->sim); const Rival& V = *Field.back(); FDriftLook L2; L2.Car = UTF8_TO_TCHAR(V.carId.c_str()); L2.Paint = HexOf(V.color); AActor* A = GetWorld()->SpawnActor<AActor>(); UDriftModel* M = NewObject<UDriftModel>(A); A->SetRootComponent(M); M->SetMobility(EComponentMobility::Movable); M->RegisterComponent(); if (!M->Dress(L2)) return false; Others.Add(M);
		UE_LOG(LogDrift, Display, TEXT("Rywal %d: %s, %s, moc x%.2f, tempo %.2f"), I, UTF8_TO_TCHAR(V.name.c_str()), *L2.Car, V.tune.power, V.D.pace);
	}
	for (const auto& V : Field) Road->others.push_back(&V->sim.car); Place = R.Rivals + 1; if (R.Rivals) Run->lane = [this](double S, double Hw) { std::vector<P2> L; for (const auto& V : Field) L.push_back({V->sim.s, V->sim.proj.d}); return FreeLane(S, L, Hw); };
	Synth = NewObject<UDriftSynth>(this); Synth->SetupAttachment(Model->Shell); Synth->bAllowSpatialization = false; Synth->RegisterComponent(); Synth->Start(); if (drift::Sound* A = Snd()) { A->SetCar(CarOf(K).sound); A->Music(true); A->Intensity(0.3); }
	if (const UDriftMenu* M = UDriftMenu::Get(this)) Apply(M->Set()); else { int32 C = CamMode; FParse::Value(FCommandLine::Get(), TEXT("DriftCam="), C); CamMode = FMath::Clamp(C, 0, 6); } for (int32 I = 0; I < Others.Num(); I++) Others[I]->Pose(Field[I]->view, Field[I]->sim.car, &Field[I]->wounds.dmg, 0, 0);
	Show(0); Camera(0, true); return true;
}
void ADriftCar::Apply(const FDriftSettings& S) { Opt = S; if (!Run) return; Run->sim.car.assist = S.Assist; Run->sim.car.automatic = S.bAuto; if (S.Cam != CamMode) SetCam(S.Cam); }
void ADriftCar::SetCam(int32 I) { CamMode = (I % 7 + 7) % 7; bCut = true; }
/** Przejazd od nowa: naprawiona trasa i auta, rywale na polach startowych, odliczanie. */
void ADriftCar::RenderMode(bool bPt)
{
	if (Model) Model->RenderMode();
	for (UDriftModel* Rival : Others)
		if (Rival) Rival->RenderMode();
	if (Fx) Fx->RenderMode(bPt);
}
void ADriftCar::Crumple(bool bOn)
{
	if (!Model || !Run) return; drift::Dent D{}; D.y = .4; D.z = 1; D.dz = -1; D.depth = .0005; D.across = D.up = D.deep = .05;
	// auta już pogięte mają te shadery i muszą zachować swoje wgniecenia
	const auto Do = [&](UDriftModel* M, const Damage& Q) { if (!M || (bOn ? M->Dented() : !Creased.Contains(M))) return; if (bOn) { M->Dent(D, 1); Creased.Add(M); } else M->Mend(); M->Refresh(Q); };
	Do(Model, Run->dmg); for (int32 I = 0; I < Others.Num() && I < int32(Field.size()); I++) Do(Others[I], Field[I]->wounds.dmg); if (!bOn) Creased.Reset();
}
void ADriftCar::WarmUp(bool bOn)
{
	if (bOn == bWarmUp || !Model || !Run) return; bWarmUp = bOn;
	// wygładzony stan kamery i krople na szkle: cięcie i kabina je zerują, a gracz ma po planszy zobaczyć ten sam kadr, a nie dojeżdżanie obiektywu od nowa. Wraca przed cząstkami, bo dym rzednie tuż przed okiem. Kamera wybrana w tej samej pauzie czeka jeszcze na cięcie i ma je dostać
	double* const Eye[] = {&CutH, &CamYaw, &CamY, &CamF, &CamSp, &CamAc, &CamLat, &CamG, &CamLook, &CamSway, &TopAz, &TopD, &TopP, &TopLx, &TopLz, &TopSp, &TopF, &TopAt.X, &TopAt.Y, &TopAt.Z, &FDriftGrade::WetNow};
	if (bOn) { WarmCam = CamMode; bWarmCut = bCut; WarmEye.Reset(); for (const double* V : Eye) WarmEye.Add(*V); SetCam(6); } else { SetCam(WarmCam); bCut = bWarmCut; for (int32 I = 0; I < WarmEye.Num(); I++) *Eye[I] = WarmEye[I]; }
	Crumple(bOn); Still(bOn); if (bOn) return;
	if (const APlayerController* Pc = Cast<APlayerController>(GetController())) if (Pc->PlayerCameraManager) Pc->PlayerCameraManager->SetGameCameraCutThisFrame(); Cam->NotifyCameraCut();
}
void ADriftCar::Still(bool bWarm) { Show(0); /* wnętrze pokazuje i chowa tylko Show */ Camera(0, bWarm || bCut); Soft(0); Particles(0, bWarm); }
void ADriftCar::Again() { if (GEngine) GEngine->ForceGarbageCollection(false); /* w trakcie jazdy silnik nie sprząta, bo to przycina obraz */ Ruts.Clear(); Washed(); Run->Restart(); for (auto& V : Field) { V->Grid(); V->wounds.Mend(); } for (int32 I = 0; I < Others.Num(); I++) { Others[I]->Mend(); Others[I]->Refresh(Field[I]->wounds.dmg); Others[I]->Pose(Field[I]->view, Field[I]->sim.car, &Field[I]->wounds.dmg, 0, 0); } Place = Field.size() + 1; View = Run->sim.view; Acc = 0; DoneT = Flash = 0; Laps = Crashes = Hops = 0; bTold = false; Camera(0, true); Countdown(); if (UDriftMenu* M = UDriftMenu::Get(this)) M->ResetRun(); }
/** Liczby, których potrzebuje ekran wyniku, sklep i kariera. */
FString ADriftCar::Line() const { const Simulation& S = Run->sim; return FString::Printf(TEXT("%.0f km/h, gaz %.2f, hamulec %.2f, ręczny %.0f, skręt %.2f, gałka %.2f, bieg %d, automat %d, kamera %d, asysta %d, poślizg %.0f°, wibracje %.2f/%.2f, pauza %d, powroty %d"), S.car.speed * 3.6, Run->in.throttle, Run->in.brake, Run->in.handbrake, S.car.steer, Run->analog, S.car.gear, S.car.automatic ? 1 : 0, CamMode, int32(S.car.assist), S.car.beta / kDeg, FPlatformTime::Seconds() < RumbleTill ? RumbleS : 0, FPlatformTime::Seconds() < RumbleTill ? RumbleW : 0, bPause ? 1 : 0, Run->returns); }
FString ADriftCar::ResultJson(bool bFinished) const
{
	Scoring P = Run->score; if (Run->mode == Mode::Free && !bFinished) { P.onEvent = nullptr; P.Bank(); } /* wyjście z jazdy dowolnej zalicza trwającą serię */ FString Out; const auto W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out); const int32 N = Field.size() + 1; W->WriteObjectStart(); W->WriteValue(TEXT("finished"), bFinished); W->WriteValue(TEXT("place"), bFinished ? PlaceOf(0, Run->time, true, Field) : N); W->WriteValue(TEXT("field"), N); W->WriteValue(TEXT("score"), P.total); W->WriteValue(TEXT("best"), P.best); W->WriteValue(TEXT("time"), Run->time); W->WriteValue(TEXT("longest"), P.longest); W->WriteValue(TEXT("angle"), P.bestAngle / kDeg); W->WriteValue(TEXT("dist"), Run->Distance());
	W->WriteObjectStart(TEXT("stats")); for (const auto& Q : P.stats) W->WriteValue(FString(UTF8_TO_TCHAR(Q.first.c_str())), Q.second); W->WriteObjectEnd(); W->WriteArrayStart(TEXT("splits")); for (double V : Run->Splits()) W->WriteValue(V); W->WriteArrayEnd(); W->WriteValue(TEXT("crashes"), Run->crashes); W->WriteValue(TEXT("bumps"), Run->bumps); W->WriteValue(TEXT("returns"), Run->returns); W->WriteObjectEnd(); W->Close(); return Out;
}
/** Wibracje pada: mocny i słaby silnik przez Ms milisekund. */
void ADriftCar::Rumble(double Strong, double Weak, double Ms) { const double Now = FPlatformTime::Seconds(); if (Now > RumbleTill || Strong >= RumbleS) { RumbleS = clampd(Strong, 0, 1); RumbleW = clampd(Weak, 0, 1); RumbleTill = Now + Ms / 1000; } }
void ADriftCar::ReadInput(double Dt)
{
	const APlayerController* P = Cast<APlayerController>(GetController()); if (DemoT > 0) { Run->in = drift::Input(); Run->in.throttle = std::max(0., DemoGas); Run->in.brake = std::max(0., -DemoGas); Run->dir = DemoSteer; if (DemoSteer >= 9) /* trzyma tor w stałej odległości od środka drogi */ { const drift::Car& C = Run->sim.car; const Proj Q = Path->At(Run->sim.s + 6 + C.speed * .35); const double Tx = Q.cx + Q.lx * DemoD - C.x, Tz = Q.cz + Q.lz * DemoD - C.z; Run->hasAnalog = true; Run->analog = drift::clampd(drift::wrapPi(std::atan2(Tx, Tz) - C.yaw) * 4, -1, 1); return; } Run->hasAnalog = false; return; } if (Drill != 0) { if (DrillT == 0) for (Wheel& W : Run->sim.car.wheels) W.hot = W.lay = 1; /* rozgrzana guma */ DrillT += Dt; Run->in = drift::Input(); Run->in.throttle = 1; Run->in.handbrake = DrillT < .6 ? 1 : 0; Run->dir = Drill; Run->hasAnalog = false; return; } if (bFull) { Run->in = drift::Input(); Run->in.throttle = 1; Run->dir = 0; Run->hasAnalog = false; return; } if (!P || Run->auto_) return; const auto Down = [P](const FKey& A, const FKey& B) { return P->IsInputKeyDown(A) || P->IsInputKeyDown(B); };
	bool Up = Down(EKeys::W, EKeys::Up), Dn = Down(EKeys::S, EKeys::Down); double Dir = (Down(EKeys::A, EKeys::Left) ? 1 : 0) - (Down(EKeys::D, EKeys::Right) ? 1 : 0); drift::Input& In = Run->in; bool bHand = false;
	// próba tempa: te same „klawisze” o tych samych porach przy różnych FPS, -DriftPilot="0:g|3:gl|4.2:g" (g gaz, h hamulec, l i p skręt, r ręczny)
	static const FString Pilot = [] { FString S; FParse::Value(FCommandLine::Get(), TEXT("DriftPilot="), S, false); return S; }(); if (Pilot.Len()) { if (CountT <= 0) PilotT += Dt; FString Now; TArray<FString> L; Pilot.ParseIntoArray(L, TEXT("|")); for (const FString& Q : L) { FString A, B; if (Q.Split(TEXT(":"), &A, &B) && PilotT > 0 && PilotT >= FCString::Atod(*A)) Now = B; } Up = Now.Contains(TEXT("g")); Dn = Now.Contains(TEXT("h")); Dir = Now.Contains(TEXT("l")) ? 1 : Now.Contains(TEXT("p")) ? -1 : 0; bHand = Now.Contains(TEXT("r"));
		if (PilotT >= PilotAt) { PilotAt += 1; const drift::Car& C = Run->sim.car; UE_LOG(LogDrift, Display, TEXT("TEMPO %.0f s: zegar %.2f, fizyka %.2f, s %.1f, %.1f km/h, kąt %.1f, bieg %d, kadr %.1f"), PilotT, FPlatformTime::Seconds() - PilotWall, (Steps - PilotSteps) / 240., Run->sim.s, C.speed * 3.6, C.yaw / kDeg, C.gear, Cam->FieldOfView); } else if (PilotT <= 0) { PilotWall = FPlatformTime::Seconds(); PilotSteps = Steps; } }
	Run->keyThrottle += clampd((Up ? 1 : 0) - Run->keyThrottle, -9 * Dt, 7 * Dt);
	Run->keyBrake += clampd((Dn ? 1 : 0) - Run->keyBrake, -10 * Dt, 6 * Dt);
	In.handbrake = bHand || P->IsInputKeyDown(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right) ? 1 : 0;
	const double X = P->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), A = std::fabs(X) < 0.09 ? 0 : (std::fabs(X) - 0.09) / 0.91; Run->hasAnalog = A > 0; Run->analog = A > 0 ? -sgn(X) * std::pow(A, 1.45) : 0; if (P->IsInputKeyDown(EKeys::Gamepad_DPad_Left)) Dir = 1; if (P->IsInputKeyDown(EKeys::Gamepad_DPad_Right)) Dir = -1; Run->dir = clampd(Dir, -1, 1);
	const double G = Trigger(P->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis), 0.62), H = Trigger(P->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis), 0.9);
	In.throttle = !Up && G > 0 ? G : std::max(Run->keyThrottle, G);
	In.brake = !Dn && H > 0 ? H : std::max(Run->keyBrake, H);
	for (const auto& [Q, D] : {MakeTuple(EKeys::E, 1), MakeTuple(EKeys::LeftControl, 1), MakeTuple(EKeys::RightControl, 1), MakeTuple(EKeys::Gamepad_RightShoulder, 1), MakeTuple(EKeys::Q, -1), MakeTuple(EKeys::LeftShift, -1), MakeTuple(EKeys::RightShift, -1), MakeTuple(EKeys::Gamepad_LeftShoulder, -1)}) if (P->WasInputKeyJustPressed(Q) && CountT <= 0) { UDriftMenu* M = UDriftMenu::Get(this); if (bMenu && Run->sim.car.automatic) { Run->sim.car.automatic = Opt.bAuto = false; Say(TEXT("toast"), TEXT("SKRZYNIA MANUALNA")); if (M) M->Changed(TEXT("{auto:false}")); } Run->sim.car.Shift(D); }
	if (P->WasInputKeyJustPressed(EKeys::C) || P->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) { static const TCHAR* N[] = {TEXT("IZOMETRYCZNA"), TEXT("BLISKA"), TEXT("DALEKA"), TEXT("OBROTOWA"), TEXT("ZA AUTEM"), TEXT("Z MASKI"), TEXT("Z KABINY")}; SetCam(CamMode + 1); Opt.Cam = CamMode; Say(TEXT("toast"), UDriftMenu::T(TEXT("KAMERA: {0}")).Replace(TEXT("{0}"), *UDriftMenu::T(N[CamMode]))); if (UDriftMenu* M = UDriftMenu::Get(this)) M->Changed(FString::Printf(TEXT("{cam:%d}"), CamMode)); }
	if (P->WasInputKeyJustPressed(EKeys::V) || P->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)) { const int32 I = (Run->sim.car.assist + 1) % int32(Assists().size()); Run->sim.car.assist = Opt.Assist = I; Say(TEXT("toast"), UDriftMenu::T(TEXT("ASYSTA: {0}")).Replace(TEXT("{0}"), *UDriftMenu::T(UTF8_TO_TCHAR(Assists()[I].name.c_str())))); if (UDriftMenu* M = UDriftMenu::Get(this)) M->Changed(FString::Printf(TEXT("{assist:%d}"), I)); }
	if (P->WasInputKeyJustPressed(EKeys::R) || P->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)) Run->Respawn(); if (P->WasInputKeyJustPressed(EKeys::BackSpace)) Again();
}
/** Silnik podaje, ile trwało liczenie klatki, a nie co ile obraz trafia na ekran. Przy zajętej karcie jedno skacze (10 ms, 30 ms), choć drugie jest równe, i auto szarpie. Tu krok jest równy, a różnica wraca po trochu, więc czas gry zgadza się z zegarem. */
static double Even(double Raw)
{
	static double Avg = 1 / 60., Debt = 0; if (Raw > .1 || Raw > Avg * 3 || Raw <= 0) { Avg = clampd(Raw, 1 / 240., 1 / 20.); const double Out = Raw + Debt; Debt = 0; return std::max(0.0, Out); }
	Avg += (Raw - Avg) * .08; Debt += Raw - Avg; const double Pay = clampd(Debt * .2, -Avg * .15, Avg * .15); Debt -= Pay; return Avg + Pay;
}
void ADriftCar::Tick(float DeltaTime)
{
	if (bStep) DeltaTime = 1.f / 60; // próby ze zdjęciami: każda klatka to 1/60 s, choćby zapis zdjęcia trwał dłużej
	// próby menu: -DriftFast=8 liczy przejazd osiem razy szybciej, tymi samymi krokami co zwykle
	static const int32 Fast = [] { int32 N = 1; FParse::Value(FCommandLine::Get(), TEXT("DriftFast="), N); return FMath::Clamp(N, 1, 32); }(); static bool bInner = false; if (Fast > 1 && !bInner) { bInner = true; for (int32 I = 1; I < Fast; I++) Tick(DeltaTime); bInner = false; }
	Super::Tick(DeltaTime); if (!Run) return; if (Air) Air->t = GetWorld()->GetTimeSeconds(); if (bFreeze) { Run->sim.blow = Air ? Air->Speed(Run->sim.car.x, Run->sim.car.z) : 0; if (static double Told = 0; Air && Air->t - Told > 1) { Told = Air->t; UE_LOG(LogDrift, Display, TEXT("Wiatr w %.1f s: %.1f m/s, rusza się %d drzew"), Air->t, Run->sim.blow, Track ? Track->Forest.Moving : 0); } Soft(0); Particles(FMath::Min(DeltaTime, .1f), false); return; } if (bPark) { Soft(0); Camera(0, false); /* bez cięcia: obraz składa się z kolejnych klatek jak w zwykłej jeździe */ Particles(0, false); return; } if (DemoT > 0 && (DemoT -= DeltaTime) <= 0) { bPark = true; const Simulation& Q = Run->sim; UE_LOG(LogDrift, Display, TEXT("Stop: s %.1f, d %.2f, koła: woda %.2f %.2f %.2f %.2f, ślad %.2f %.2f %.2f %.2f"), Q.s, Q.proj.d, Q.car.wheels[0].water, Q.car.wheels[1].water, Q.car.wheels[2].water, Q.car.wheels[3].water, Q.car.wheels[0].carry, Q.car.wheels[1].carry, Q.car.wheels[2].carry, Q.car.wheels[3].carry); } if (bPause) { Rumble(0, 0, 0); RumbleTill = 0; if (bWarmUp) Still(true); return; } if (bHold) { Still(true); return; } static const bool bRaw = FParse::Param(FCommandLine::Get(), TEXT("DriftNierowno")); const double Dt = bStep || bRaw || bInner || Fast > 1 ? double(DeltaTime) : Even(DeltaTime); Wall += DeltaTime; ReadInput(Dt); Simulation& S = Run->sim; bool bSnap = false; Clock += Dt;
	if (CountT > 0)
	{
		CountT -= Dt; const int32 N = FMath::CeilToInt32(CountT / 0.8); if (N != LastCount && N > 0) { LastCount = N; Say(TEXT("count"), FString::FromInt(N)); if (drift::Sound* A = Snd()) A->Ui("count"); } if (CountT <= 0) { Say(TEXT("count"), TEXT("START")); if (drift::Sound* A = Snd()) A->Ui("go"); UE_LOG(LogDrift, Display, TEXT("Odliczanie: start")); }
		// auto stoi, a silnik reaguje na gaz
		drift::Car& E = S.car; const double Idle = E.spec->idle; E.rpm += (Idle + Run->in.throttle * (E.spec->redline * 0.82 - Idle) - E.rpm) * std::min(1.0, Dt * 6); E.throttle = Run->in.throttle; Acc = 0; Rivals(Dt, false); Show(Dt); Soft(Dt); Camera(Dt, bCut); Noise(Dt, E.gear); Particles(Dt, false); return;
	}
	// stały krok 240 Hz; przy dłuższej przerwie nie nadrabia więcej niż 0,12 s, tak jak oryginał
	const size_t SplitsBefore = Run->Splits().size();
	const int32 Gear0 = S.car.gear; Acc = std::min(Acc + Dt, 0.12); while (Acc >= kDt) { const Pose Was = S.prev = S.Snap(); const int N = Run->returns; Run->Step(); Steps++; Acc -= kDt; if (Run->hops != Hops && Run->glide) { Hops = Run->hops; S.prev = Was; Glide(); } if (Run->returns != N || Run->laps != Laps || Run->hops != Hops) { S.prev = S.Snap(); bSnap = true; } if (Run->hops != Hops) { Hops = Run->hops; Ruts.Clear(); if (Fx && Fx->Get()) Fx->Get()->Clear(); } if (Run->laps != Laps) { Laps = Run->laps; Flash = .6; Say(TEXT("toast"), TEXT("NOWE OKRĄŻENIE")); } if (!Field.empty()) Duel(kDt); }
	const auto& Splits = Run->Splits();
	if (Splits.size() > SplitsBefore) ShowCheckpoint(int32(Splits.size()) - 1, Splits.back());
	View = Between(S.prev, S.Snap(), bSnap ? 1 : Acc / kDt); Impacts(Dt);
	if (Field.size()) { S.view = View; Rivals(Dt, true); } Flash = std::max(0.0, Flash - Dt * 1.6); if (!Run->done) Rules(Dt); if (Run->finished && !Run->done) { Finish(); if (!bMenu) { Again(); bSnap = true; } else Run->done = true; }
	// ekran wyniku pojawia się chwilę po mecie, a auto samo hamuje
	if (Run->done && !bTold && (DoneT += Dt) > 1.5) { bTold = true; if (drift::Sound* A = Snd()) A->Active(false); if (UDriftMenu* M = UDriftMenu::Get(this)) M->Finish(); }
	if (std::fabs(S.car.beta) > 12 * kDeg && S.car.speed > 7) Rumble(0.05, std::min(0.35, S.car.speed / 90), 60); if (APlayerController* Pc = Cast<APlayerController>(GetController())) { const bool bOn = FPlatformTime::Seconds() < RumbleTill && !Run->auto_; Pc->ForceFeedbackScale = 1; static const FName Tag(TEXT("Drift")); if (bOn) { Pc->PlayDynamicForceFeedback(RumbleS, 0.05f, true, false, true, false, EDynamicForceFeedbackAction::Start); Pc->PlayDynamicForceFeedback(RumbleW, 0.05f, false, true, false, true, EDynamicForceFeedbackAction::Start); } }
	{ double Stony = 0; for (const Surface* K : S.env.kind) if (K) Stony += K->bump * .25; if (Stony > 0 && !S.air && FPlatformTime::Seconds() > RumbleTill) Rumble(.05 * Stony * smooth(3, 20, S.car.speed), .11 * Stony * smooth(1, 14, S.car.speed), 70); } Show(Dt); Soft(Dt); Camera(Dt, bSnap || bCut); Noise(Dt, Run->back.Frozen() ? S.car.gear : Gear0); Particles(Dt, false); ReturnTest(Dt);
}
/** Trasa bez końca wraca na początek pętli: miejsca są takie same, więc auto, kamera, dym i ślady przesuwają się razem i nic nie widać. */
void ADriftCar::Glide()
{
	const V3 D = Run->shift; Simulation& S = Run->sim; S.prev.x += D.x; S.prev.y += D.y; S.prev.z += D.z; Ruts.Move(D, S.car.x, S.car.z); if (Fx && Fx->Get()) Fx->Get()->Move(D, S.car.x, S.car.z); TopAt += FVector(D.x, D.y, D.z); CamY += D.y;
	// silnik porównuje klatkę z poprzednią: podajemy mu poprzednie położenia już po przesunięciu, inaczej DLSS i rozmycie zobaczyłyby skok o kilka kilometrów
	const FVector By = DriftSpace::Pos(D.x, D.y, D.z); FMotionVectorSimulation& M = FMotionVectorSimulation::Get(); ForEachComponent<UPrimitiveComponent>(false, [&](UPrimitiveComponent* C) { FTransform T = C->GetComponentTransform(); T.AddToTranslation(By); M.SetPreviousTransform(C, T); }); FTransform T = Cam->GetComponentTransform(); T.AddToTranslation(By); M.SetPreviousTransform(Cam, T);
	UE_LOG(LogDrift, Display, TEXT("Pętla: powrót o %.0f m bez cięcia, dystans %.0f m"), D.Len(), Run->Distance());
}
/** Jeden krok wyścigu, 240 razy na sekundę jak jazda gracza: rywale ruszają po graczu, potem auta rozsuwają się i oddają sobie pęd (kolejność z src/game/race.js). Raz na klatkę zderzenia zależałyby od liczby FPS. */
void ADriftCar::Duel(double Dt)
{
	Simulation& S = Run->sim; std::vector<Simulation*> All{&S}; for (auto& V : Field) All.push_back(&V->sim); for (auto& V : Field) V->Update(Dt, true, S.s, All, Run->RaceTime());
	Pairs.clear(); Hit Mine; Collide(All, Pairs, Mine); if (Mine.v > 0) { Mine.car = true; S.AddHit(Mine); }
	if (Track) for (const CarHit& P : Pairs) if (P.h.v > 2) Track->Life.Bangs.Add({P.h.x, P.h.z, P.h.v}); // zderzenia aut słyszą ludzie i zwierzęta przy trasie
	for (const CarHit& P : Pairs) { Hit H = P.h; H.v *= .75; if (P.a == 0) Run->Wreck(H); else if (Field[P.a - 1]->hurt) Field[P.a - 1]->wounds.Wreck(Field[P.a - 1]->sim.car, H, 1, Clock); if (Rival& B = *Field[P.b - 1]; B.hurt) B.wounds.Wreck(B.sim.car, H, -1, Clock); if (P.a && Fx && Fx->Get()) Fx->Get()->Hit(P.h, Field[P.a - 1]->sim.car); }
}
/** Obraz i dźwięk rywali, raz na klatkę. */
void ADriftCar::Rivals(double Dt, bool bRun)
{
	if (Field.empty()) return; Simulation& S = Run->sim; if (!bRun) { std::vector<Simulation*> All{&S}; for (auto& V : Field) All.push_back(&V->sim); for (auto& V : Field) V->Update(Dt, false, S.s, All, Run->RaceTime()); }
	if (bRun)
	{
		for (auto& V : Field) V->sim.view = Between(V->sim.prev, V->sim.Snap(), Acc / kDt);
		// zderzenia rywali z otoczeniem: iskry, kołyszące się drzewa i dźwięk cichnący z odległością
		drift::Effects* F = Fx ? Fx->Get() : nullptr; drift::Sound* A = Snd(); for (auto& V : Field)
		{
			const Car& C = V->sim.car; const double Far = hyp(C.x - S.car.x, C.z - S.car.z); if (F && Far < 120) for (const Tear& T : V->sim.tears) if (T.kind != "tyres") F->Torn(T.x, T.z, T.kind == "stone", C); V->sim.tears.clear();
			for (const Hit& H : V->fresh) { if (Track && H.v > 2 && Far < 300) Track->Life.Bangs.Add({C.x, C.z, H.v}); if (Far > 120) continue; if (F) { if (H.own && V->sim.off) F->Bump(H.x, H.y, H.z, C.vx, C.vz, 4 + H.v, 300, true, H.y + .02); else F->Hit(H, C); } if (H.o) { Road->Struck(H); if (Track && H.o->kind == 't' && !H.o->soft) Track->Plants.Shiver(H.o->x, H.o->z, std::min(1.0, .35 + H.v / 9)); } if (const double K = H.v / (1 + .07 * Far); A && K > .9) A->Impact(K); } V->fresh.clear();
		}
		if (!Run->done) Place = PlaceOf(S.s, Run->time, false, Field);
	}
	for (int32 I = 0; I < Others.Num(); I++) { Rival& V = *Field[I]; V.view = V.sim.view; Others[I]->Pose(Low(V.view, I + 1, V.sim, Dt), V.sim.car, &V.wounds.dmg, Dt, Clock); if (Wounds(V.wounds, Others[I], V.sim.car, V.view, FString::Printf(TEXT("r%d:"), I), hyp(V.sim.car.x - S.car.x, V.sim.car.z - S.car.z) < 40)) Others[I]->Refresh(V.wounds.dmg); }
}
double ADriftCar::Aspect() const { if (const UWorld* W = GetWorld()) if (const APlayerController* P = W->GetFirstPlayerController()) { int32 Vx = 0, Vy = 0; P->GetViewportSize(Vx, Vy); if (Vx > 0 && Vy > 0) return double(Vx) / Vy; } return 1.6; }
/** Skutki zderzeń w kolejności z src/game/race.js: wstrząs, uszkodzenia, potem ruchome otoczenie i jego uderzenia w auto. */
drift::Sound* ADriftCar::Snd() const { return Synth ? Synth->Get() : nullptr; }
void ADriftCar::Backfire() { if (drift::Sound* A = Snd()) A->Pop(); if (Fx && Fx->Get()) Fx->Get()->Backfire(Run->sim.car); }
void ADriftCar::Particles(double Dt, bool bWarm) { if (!Fx) return; bool bTunnel = false; for (const Span& Q : Path->def.tunnels) bTunnel |= Run->sim.s >= Q.s0 && Run->sim.s <= Q.s1; if (drift::Effects* F = Fx->Get(); F && !bWarm && Dt > 0) for (int32 I = 0; I < int32(Field.size()); I++) F->Other(I + 1, Dt, Field[I]->sim, Run->sim.car); Fx->Step(Dt, *Run, Cam->GetComponentTransform(), Model->Brake, bTunnel, bWarm); }
/** Silnik, opony, wiatr, skrzynia i muzyka; kolejność i progi z src/game/race.js. */
void ADriftCar::Noise(double Dt, int32 Gear)
{
	drift::Sound* A = Snd(); const Simulation& S = Run->sim; const Car& C = S.car; if (C.gear != Gear) { if (A) A->Shift(C.gear - Gear); if (Gear > 0 && C.gear > Gear && C.throttle > .5 && C.speed > 4) { Shake = std::max(Shake, .34); CamAc -= 5; } /* kamera czuje zmianę biegu */ if ((Gear > 0 && C.gear > 0 && C.rpm > C.spec->redline * 0.72 && C.throttle > 0.4) || (C.gear > 0 && C.gear < Gear && C.speed > 12 && FMath::FRand() < 0.6f)) Backfire(); }
	if (C.limiter && !bWasLim && FMath::FRand() < 0.22f) Backfire(); bWasLim = C.limiter; if (!A) return; const drift::Theme& T = Path->def.theme; drift::SoundWorld W; W.cover = T.cover; W.wet = T.wet > 0.5 && Path->Dry(S.s) < 0.5; W.rain = T.rain; W.low = true; if (Air) W.blow = S.blow; for (const Span& Q : Path->def.tunnels) W.tunnel |= S.s >= Q.s0 && S.s <= Q.s1;
	A->Update(S, W, Dt); A->Intensity(CountT > 0 ? 0.3 : 0.45 + 0.055 * Run->score.mult);
}
/** Zapora wypełniona piaskiem: jej pęknięta odmiana jest zapisana pod innym numerem siatki. */
static bool M_Sand(const Scenery& Q, int Mesh) { for (const auto& N : Q.names) if (N.sand == 1 && N.hit == Mesh) return true; return false; }
void ADriftCar::Impacts(double Dt)
{
	drift::Sound* A = Snd(); const Simulation& S = Run->sim; drift::Effects* F = Fx ? Fx->Get() : nullptr; if (F) for (const Tear& T : S.tears) if (T.kind != "tyres") F->Torn(T.x, T.z, T.kind == "stone", S.car); const auto Bang = [&](double X, double Z, double K) { if (Track && K > 2) Track->Life.Bangs.Add({X, Z, K}); }; for (const Hit& H : Run->fresh) { Bang(S.car.x, S.car.z, H.v); if (F) { if (H.own && S.off) F->Bump(H.x, H.y, H.z, S.car.vx, S.car.vz, 4 + H.v, 300, true, H.y + .02); /* blacha ryje w ziemi: kurz i grudy zamiast iskier */ else F->Hit(H, S.car); } if (H.o) { Road->Struck(H); static const bool bTell = FParse::Param(FCommandLine::Get(), TEXT("DriftPlants")); if (bTell) UE_LOG(LogDrift, Display, TEXT("Uderzony obiekt '%c' r %.2f H %.1f, siła %.1f, kołysań %d, próby ruchu drzew %d"), TCHAR(H.o->kind), H.o->r, H.o->H, H.v, int32(Road->swings.size()), Track ? Track->Found : -1); if (Track && H.o->kind == 't' && !H.o->soft) Track->Plants.Shiver(H.o->x, H.o->z, std::min(1.0, .35 + H.v / 9)); if (A && H.o->kind == 't') A->Rustle(std::min(1.0, H.v / 9)); } if (A && H.v > 0.9) A->Impact(H.v); if (H.v > 0.9) { Shake = std::max(Shake, std::min(1.0, H.v / 9)); Rumble(H.v / 8, .4, 160); } } Run->fresh.clear(); Road->Update(Dt); for (const Scenery::Snap& Q : Road->snaps) { Bang(S.car.x, S.car.z, 9); Shake = std::max(Shake, 0.6); if (A) A->Impact(7); if (F) { const Proj P = Path->At(Q.s); const double D = (P.hw + Path->Shoulder(Q.s, Q.side)) * Q.side; F->Snap(P.cx + P.lx * D, P.cy, P.cz + P.lz * D, S.car); } } Road->snaps.clear();
	const auto Made = [&](int M) { return M < 0 ? 'm' : Scenery::MadeOf(Road->names[M].n); }; const auto Far = [&](const V3& P) { return hyp(P.x - S.car.x, P.z - S.car.z); };
	for (const Scenery::Event& E : Road->events)
	{
		if (E.kind == 'r' && E.mass > 30 && E.car >= 1 && E.car <= int(Field.size()) && Field[E.car - 1]->hurt) { Rival& V = *Field[E.car - 1]; V.wounds.Wreck(V.sim.car, Scenery::Blow(E.x, E.speed, E.mass, V.sim.car), 1, Clock); }
		if (E.mesh >= 0 ? Road->names[E.mesh].mass > 12 : E.mass > 12) Bang(E.x.x, E.x.z, E.speed * .35); const double D = Far(E.x), Near = 1 / (1 + D * .06), K = FMath::Clamp(E.speed / 14, .15, 1.); const double Mass = E.mesh >= 0 ? Road->names[E.mesh].mass : E.mass; /* strzęp siatki albo odłamek bandy nie ma własnego modelu */ const char M = E.kind == 'd' && M_Sand(*Road, E.mesh) ? 's' : Made(E.mesh); if (D > 140) continue;
		if (F && E.kind != 'r') F->Scatter(M, E.x.x, E.x.y, E.x.z, E.v.x, E.v.z, K, Ground->GroundAt(E.x.x, E.x.z) + .02); if (A) A->Knock(M, E.speed * Near, Mass > 0 ? Mass : 60);
	}
	Road->events.clear(); for (const Scenery::Jolt& J : Road->jolts) { Wheel& W = (J.car && J.car <= int(Field.size()) ? Field[J.car - 1]->sim.car : Run->sim.car).wheels[J.wheel]; W.bv = std::max(W.bv, J.h * 80); if (!J.car) { Shake = std::max(Shake, std::min(.5, J.h * 3.2)); Rumble(std::min(1.0, J.h * 5), .3, 90); if (A) A->Impact(1 + J.h * 14); } } Road->jolts.clear();
	if (F) { for (const auto& Q : Road->bodies) if (Q->leak > 0 && Far(Q->x) < 90) { const V3 Up = Q->q.Turn({1, 0, 0}); F->Pour(false, Q->x.x + Up.x * .2, Q->x.y, Q->x.z + Up.z * .2, Up.x * 1.4, Up.z * 1.4, std::min(1., Q->leak / 1.2), Dt, Ground->GroundAt(Q->x.x, Q->x.z) + .02); } for (const Scenery::Jet& Q : Road->jets) if (Far(Q.x) < 120) F->Pour(true, Q.x.x, Q.x.y, Q.x.z, 0, 0, 1, Dt, Ground->GroundAt(Q.x.x, Q.x.z) + .02); }
	for (const Scenery::Bump& B : Road->bumps) { const char Mk = B.rock ? 'b' : Made(B.mesh); if (F) { if (Mk == 'm' || B.rock) F->Bump(B.x.x, B.x.y, B.x.z, B.v.x, B.v.z, B.speed, B.mass, B.rock, B.x.y - B.h.y); else if (B.speed > 2.5) F->Scatter(Mk, B.x.x, B.x.y, B.x.z, B.v.x, B.v.z, std::min(.6, B.speed / 26), B.x.y - B.h.y); } const double K = B.speed * std::min(1.0, 0.14 + B.mass / 260); if (A && B.speed > .8 && Clock - LastKnock > .018) { LastKnock = Clock; A->Knock(Mk, B.speed, B.mass); } if (Clock - LastBump > 0.05 || K > 3) { LastBump = Clock; if (A && B.mass > 25) A->Impact(std::min(9.0, K * 0.6)); } if (B.mass > 300 && B.speed > 3) Rumble(std::min(1.0, K / 8), .4, 160); if (B.mass > 40) Bang(B.x.x, B.x.z, K); if (B.mass > 40) Shake = std::max(Shake, std::min(0.9, K / 9)); if (B.mass <= 30) continue; Run->Wreck(Scenery::Blow(B.x, B.speed, B.mass, S.car)); } Road->bumps.clear();
	bool bDirty = false; if (Mends != Run->mends) { Mends = Run->mends; bDirty = true; Model->Mend(); if (Fx && Fx->Get()) Fx->Get()->Clear(); } if (Wounds(Run->wounds, Model, S.car, View, FString(), true) || bDirty) Model->Refresh(Run->dmg); if (!Track) return; Track->Sync(*Road);
	TArray<Car*> Near{&Run->sim.car}; for (const auto& V : Field) if (hyp(V->sim.car.x - S.car.x, V->sim.car.z - S.car.z) < 70) Near.Add(&V->sim.car); FDriftPlants& Pl = Track->Plants; Pl.Step(Dt, Near);
	for (const FDriftPlants::FBrush& Q : Pl.Brushes) { const Car& C = *Near[Q.Car]; if (F && Q.bDry) F->Scatter('w', Q.X, Q.Y + .2, Q.Z, C.vx * .4, C.vz * .4, .5 * Q.K, Q.Y); else if (F) F->Brush(Q.X, Q.Y, Q.Z, Q.H, C.vx, C.vz, Q.K); if (Q.bDry && A) A->Knock('w', 3 + 5 * Q.K, 6 * Q.H); if (A && Q.H > .9 && Clock - LastBrush > .07) { LastBrush = Clock; A->Rustle(.45 * Q.K * std::min(1., Q.H / 2.2) / (1 + .08 * hyp(Q.X - S.car.x, Q.Z - S.car.z))); } }
}
void ADriftCar::EndPlay(const EEndPlayReason::Type Why) { for (auto& Q : Soils) Q.Value.Wait(); Soils.Reset(); Super::EndPlay(Why); }
bool ADriftCar::Soil()
{
	for (int32 I = Soils.Num() - 1; I >= 0; I--) if (Soils[I].Value.IsReady()) { Ground->Put(Soils[I].Key.X, Soils[I].Key.Y, Soils[I].Value.Consume()); Soils.RemoveAtSwap(I); }
	const double S = Run->sim.s, End = Path->Length() - 2; bool bAll = true; const auto Want = [&](double A, double D, bool bNeed) { const Proj P = Path->At(std::max(0., A)); FIntPoint K; Ground->Cell(P.cx + P.lx * D, P.cz + P.lz * D, K.X, K.Y); if (Ground->Has(K.X, K.Y)) return; if (bNeed) bAll = false; if (Soils.Num() < 3 && !Soils.ContainsByPredicate([&K](const auto& Q) { return Q.Key == K; })) { const drift::World* W = Ground.Get(); Soils.Emplace(K, Async(EAsyncExecution::ThreadPool, [W, K] { return W->Build(K.X, K.Y); })); } };
	for (double A = S - 40; A < std::min(S + 460, End); A += 32) for (const double D : {0., -40., 40., -76., 76.}) Want(A, D, true);
	for (const auto& V : Field) for (double A = V->sim.s - 10; A < std::min(V->sim.s + 150, End); A += 32) for (const double D : {0., -40., 40.}) Want(A, D, false); // rywale też wypadają z drogi
	return bAll;
}
/** Zwierzęta przy trasie: płoszy je każde auto, a ich odgłosy cichną z odległością. */
void ADriftCar::Live()
{
	if (!Track) return; FDriftLife& L = Track->Life; TArray<FDriftLife::FCar, TInlineAllocator<8>> Q; const Car& C = Run->sim.car; Q.Add({C.x, C.z, C.vx, C.vz}); for (const auto& R : Field) { const Car& E = R->sim.car; Q.Add({E.x, E.z, E.vx, E.vz}); }
	static const double Boom = [] { float V = 0; FParse::Value(FCommandLine::Get(), TEXT("DriftBoom="), V); return double(V); }(); if (static double Due = 0; Boom > 0 && GetWorld()->GetTimeSeconds() > Due) { /* próba: udawane zderzenie na krawędzi drogi 22 m przed autem */ Due = GetWorld()->GetTimeSeconds() + Boom; static double Sg = 1; Sg = -Sg; const Proj P = Path->At(std::min(Run->sim.s + 22., double(Path->Length()) - 5)); L.Bangs.Add({P.cx + P.lx * P.hw * Sg, P.cz + P.lz * P.hw * Sg, 9}); UE_LOG(LogDrift, Display, TEXT("Próba: huk przy s %.0f"), P.s); } L.Step(GetWorld()->GetTimeSeconds(), Run->sim.s, Air.Get(), Q, Soil()); Track->Traffic.Step(GetWorld()->GetTimeSeconds(), DriftSpace::Pos(C.x, C.y, C.z)); drift::Sound* A = Snd(); if (A) for (const FDriftLife::FCue& U : L.Cues) { const double Dx = U.X - C.x, Dz = U.Z - C.z, D = hyp(Dx, Dz); A->Wild(int32(U.Kind), U.K / (1 + .055 * D)); }
	static const bool bTell = FParse::Param(FCommandLine::Get(), TEXT("DriftTellLife")); if (static double Told = -9; bTell && FMath::Abs(GetWorld()->GetTimeSeconds() - Told) > 2) { Told = GetWorld()->GetTimeSeconds(); UE_LOG(LogDrift, Display, TEXT("Życie: s %.0f, sztuk %d, najdłużej %.2f ms: %s"), Run->sim.s, L.Num(), L.Worst, *L.Tell()); }
}
/** Próby: miejsca roślin i pni, w które da się wjechać z drogi (-DriftPlants). */
void ADriftCar::Tell()
{
	if (FString Fd; FParse::Value(FCommandLine::Get(), TEXT("DriftFind="), Fd)) for (const Piece& Q : Road->pieces) if (FString N = UTF8_TO_TCHAR(Road->names[Q.mesh].n.c_str()); [&] { TArray<FString> L; Fd.ParseIntoArray(L, TEXT("+")); return L.ContainsByPredicate([&N](const FString& K) { return N.StartsWith(K); }); }()) { const Proj P = Path->Project(Q.p.x, Q.p.z, Q.chunk * 40 + 20); UE_LOG(LogDrift, Display, TEXT("Przedmiot %s: s %.1f, d %.2f"), *N, P.s, P.d); }
	if (FParse::Param(FCommandLine::Get(), TEXT("DriftPlants"))) { int32 K[4] = {}; Track->Plants.Each([&](double X, double Z, double H, double R, FDriftPlants::EKind Kind) { if (K[Kind] >= 14) return; double Best = 1e9; int32 At = 0; for (int32 I = 0; I < Path->Length(); I += 4) if (const double Q = hyp(Path->x[I] - X, Path->z[I] - Z); Q < Best) { Best = Q; At = I; } if (Best > 11 || At < 60 || At > Path->Length() - 80) return; const Proj P = Path->Project(X, Z, At); const std::string& E = Ground->EdgeAt(P.s, P.d < 0 ? -1 : 1).t; if (E != "none" && E != "cones" && E != "plastic") return; if (std::fabs(P.d) > P.hw + (Kind == FDriftPlants::Tree ? 5 : 4.2)) return; K[Kind]++; UE_LOG(LogDrift, Display, TEXT("Roślina %d: s %.1f, d %.2f, wysokość %.1f, promień %.2f, brzeg %s"), int32(Kind), P.s, P.d, H, R, UTF8_TO_TCHAR(E.c_str())); }); UE_LOG(LogDrift, Display, TEXT("Roślin, które reagują na auto: %d"), Track->Plants.Num()); int32 Lg = 0; for (const Piece& Q : Road->pieces) if (!Road->names[Q.mesh].n.compare(0, 4, "log_")) { const Proj P = Path->Project(Q.p.x, Q.p.z, Q.chunk * 40 + 20); const std::string& E = Ground->EdgeAt(P.s, P.d < 0 ? -1 : 1).t; if (Lg < 14 && P.s > 60 && std::fabs(P.d) < P.hw + 9 && (E == "none" || E == "cones" || E == "plastic")) { Lg++; UE_LOG(LogDrift, Display, TEXT("Pień: s %.1f, d %.2f, wysokość %.2f"), P.s, P.d, Q.y1 - Q.y0); } } }
}
void ADriftCar::Attach(ADriftTrackActor* T)
{
	Track = T; Fx = FParse::Param(FCommandLine::Get(), TEXT("DriftNoFx")) ? nullptr : GetWorld()->SpawnActor<ADriftFx>(); drift::FxCar C; C.zf = Model->Zf; C.zr = Model->Zr; C.pipes.clear(); for (const FVector& P : Model->Pipes) C.pipes.push_back({P.X, P.Y, P.Z}); C.paint = {Model->Coat.R, Model->Coat.G, Model->Coat.B}; if (Fx && !Fx->Setup(*Ground, Path->def.theme, C, T->SunDir)) { Fx->Destroy(); Fx = nullptr; } if (Fx) for (const auto& Q : T->Stars) Fx->Stars.Add({Q.At, Q.C}); if (Fx) Fx->Vents = T->Vents; if (Fx && Fx->Get()) Fx->Get()->breeze = Air.Get(); if (Air) { Ruts.Put(TEXT("Wv"), FLinearColor(float(Air->dx), float(Air->dz), float(Air->Mean()), float(Air->Rise()))); UE_LOG(LogDrift, Display, TEXT("Wiatr: %.1f m/s, w podmuchach do %.1f, kierunek %.2f %.2f, kołyszących się drzew %d"), Air->Mean(), Air->Mean() + Air->Rise(), Air->dx, Air->dz, T->Forest.Num()); }
	T->Life.Setup(*T, *Path, *Ground, T->Theme, Run->auto_ || FParse::Param(FCommandLine::Get(), TEXT("unattended")) ? 7 : uint32(FMath::Rand()), &T->Plants); T->Life.Blocks = [T](TArray<FDriftLife::FBlock>& Q) { T->Yard(Q); }; T->Traffic.Setup(*T, FString::Printf(TEXT("/Game/Drift/%s/"), *T->Folder), T->Decks, 11); for (const TCHAR* L : {TEXT("wing"), TEXT("mirrorL"), TEXT("mirrorR")}) { for (UStaticMeshComponent* Q : Model->Loose(L)) T->CarParts.FindOrAdd(L).Add(Q); for (int32 I = 0; I < Others.Num(); I++) for (UStaticMeshComponent* Q : Others[I]->Loose(L)) T->CarParts.FindOrAdd(FString::Printf(TEXT("r%d:%s"), I, L)).Add(Q); }
}
bool ADriftCar::Wounds(drift::Wounds& W, UDriftModel* M, const Car& C, const drift::Pose& V, const FString& Prefix, bool bLoud)
{
	if (W.wrecks.empty() && W.scuffs.empty()) return false; const auto R = [this] { return Road->Random() - 0.5; }; const Quat Q = V.full ? V.q : Quat::Axis({0, 1, 0}, V.yaw) * Quat::Axis({1, 0, 0}, -V.pitch) * Quat::Axis({0, 0, 1}, V.roll); const V3 At{C.x, C.y, C.z};
	for (const HitResult& H : W.wrecks)
	{
		if (drift::Sound* A = Snd(); A && bLoud) A->Crash(H.e, int(H.lamps.size()) + (W.dmg.glass ? 1 : 0)); M->Dent(H.dent, H.dent.x * 7 + H.dent.z * 3 + 10); if (Fx && Fx->Get()) { const V3 P = At + Q.Turn({H.x, 0.55, H.z}), N = Q.Turn({H.nx, 0, H.nz}); Fx->Get()->Shatter(P.x, P.y, P.z, N.x, N.z, H.e, H.lamps, C); }
		for (const std::string& L : H.lost)
		{
			// część odrywa się i leci dalej własnym pędem
			const TArray<UStaticMeshComponent*> P = M->Loose(UTF8_TO_TCHAR(L.c_str())); if (!P.Num()) continue; FBox B(ForceInit); for (const UStaticMeshComponent* K : P) B += K->GetStaticMesh()->GetBoundingBox(); const FVector Bc = B.GetCenter() / 100, Be = B.GetExtent() / 100; const V3 Mid{-Bc.Y, Bc.Z, Bc.X}, Half{Be.Y, std::max(0.02, Be.Z), Be.X};
			drift::Body& O = Road->Add(Shape::Part, At + Q.Turn(Mid) + V3{0, 0.12, 0}, {C.vx * 0.75 + R() * 2, 2.2 + Road->Random() * 1.6, C.vz * 0.75 + R() * 2}, Half, 4, L == "wing" ? 7 : 1.2); O.part = std::string(TCHAR_TO_UTF8(*Prefix)) + L; O.q = Q; O.mid = Mid;
		}
		// odpryski lakieru i plastiku
		if (H.e > 0.12) for (int I = 0; I < 3 + H.e * 8; I++) { const double A = 0.02 + std::pow(Road->Random(), 2) * 0.07; const V3 Half{A, 0.005, A * (0.5 + Road->Random() * 0.6)}, P = At + Q.Turn({H.x, 0.55, H.z}), N = Q.Turn({H.nx, 0, H.nz}); drift::Body& O = Road->Add(Shape::Shard, P + V3{R() * 0.4, R() * 0.3, R() * 0.4}, {C.vx * (0.4 + Road->Random() * 0.5) + N.x * 2 + R() * 4, 1 + Road->Random() * 2.4, C.vz * (0.4 + Road->Random() * 0.5) + N.z * 2 + R() * 4}, Half, 9, 0.4); O.scale = Half * 2; const float Cl[3] = {M->Coat.R, M->Coat.G, M->Coat.B}, Dk[3] = {.012f, .012f, .014f}; for (int J = 0; J < 3; J++) O.col[J] = I % 2 ? Cl[J] : Dk[J]; }
	}
	for (const drift::Wounds::Scuff& S : W.scuffs) M->Scuff(S.x, 0.55 + R() * 0.12, S.z, S.k); W.wrecks.clear(); W.scuffs.clear(); return true;
}
void ADriftCar::Launch(double S, double D, double Turn, double V, const FVector& Eye, bool bWith)
{
	bRide = bWith; bFull = false; Drill = DrillT = 0;
	Run->Restart(); Simulation& M = Run->sim; PlaceAt(S, D, Turn); Car& C = M.car; C.vx = std::sin(C.yaw) * V; C.vz = std::cos(C.yaw) * V; C.speed = V; if (C.body.on) { M.Aim(C.yaw, V); View = M.view; } Shake = 0; CountT = 0;
	// próba staranowania: -DriftRam="ile m przed autem,d,km/h|…" ustawia kolejnych rywali przy aucie zamiast na starcie
	{ FString T; TArray<FString> L, W; if (FParse::Value(FCommandLine::Get(), TEXT("DriftRam="), T, false)) T.ParseIntoArray(L, TEXT("|")); for (int32 I = 0; I < L.Num() && I < int32(Field.size()); I++) if (L[I].ParseIntoArray(W, TEXT(",")) == 3) { Rival& R = *Field[I]; const double Vr = FCString::Atod(*W[2]) / 3.6, Dr = FCString::Atod(*W[1]); R.Grid(); R.sim.Place(S + FCString::Atod(*W[0]), Vr, Dr); if (R.sim.car.body.on) R.sim.Aim(R.sim.car.yaw, Vr); R.bot = drift::Bot(R.sim, Dr, .9, false); R.view = R.sim.view; } }
	 if (Eye.IsZero() || bRide) { Watch = Eye * 100; Camera(0, true); return; } const Proj P = Path->At(S + Eye.X); const double X = P.cx + P.lx * Eye.Y, Z = P.cz + P.lz * Eye.Y; Watch = DriftSpace::Pos(X, std::max(P.cy, Ground->GroundAt(X, Z)) + Eye.Z, Z);
	FString Lk; TArray<FString> Lp; Look = FVector::ZeroVector; if (FParse::Value(FCommandLine::Get(), TEXT("DriftLook="), Lk, false) && Lk.ParseIntoArray(Lp, TEXT(",")) == 3) { const Proj Q = Path->At(S + FCString::Atod(*Lp[0])); const double Lat = FCString::Atod(*Lp[1]), A = Q.cx + Q.lx * Lat, B = Q.cz + Q.lz * Lat; Look = DriftSpace::Pos(A, Ground->GroundAt(A, B) + FCString::Atod(*Lp[2]), B); } Camera(0, true);
}
void ADriftCar::Demo(double S, double D, double Turn, double V, double Steer, double Gas, double T) { Launch(S, D, Turn, V, FVector::ZeroVector); bPark = false; DemoT = T; DemoSteer = Steer; DemoGas = Gas; DemoD = D; }
// drift.Near s;d;m: wypisuje wszystko, co leży w tym miejscu trasy (do szukania, skąd wziął się dziwny kształt)
static FAutoConsoleCommandWithWorldAndArgs CmdNear(TEXT("drift.Near"), TEXT("Co jest w tym miejscu: s;d;promień w m"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	TArray<FString> L; if (A.Num()) A[0].ParseIntoArray(L, TEXT(";")); ADriftCar* C = Cast<ADriftCar>(UGameplayStatics::GetActorOfClass(W, ADriftCar::StaticClass())); if (L.Num() < 3 || !C) return; const FVector P = C->Spot(FCString::Atod(*L[0]), FCString::Atod(*L[1])); const double R = FCString::Atod(*L[2]) * 100;
	for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
	{
		if (It->GetWorld() != W || !It->IsRegistered()) continue; const auto* I = Cast<UInstancedStaticMeshComponent>(*It); const auto* M = Cast<UStaticMeshComponent>(*It); const FString Name = M && M->GetStaticMesh() ? M->GetStaticMesh()->GetName() : It->GetName(), Mat = It->GetNumMaterials() && It->GetMaterial(0) ? It->GetMaterial(0)->GetName() : FString();
		if (I && M->GetStaticMesh()) { const FBox B = M->GetStaticMesh()->GetBoundingBox(); for (int32 K = 0; K < I->GetInstanceCount(); K++) { FTransform T; I->GetInstanceTransform(K, T, true); if (const FBox Q = B.TransformBy(T); Q.ComputeSquaredDistanceToPoint(P) < R * R) UE_LOG(LogDrift, Display, TEXT("Obok: %s [%d] %s, rozmiar %s"), *Name, K, *Mat, *(Q.GetSize() / 100).ToCompactString()); } }
		else if (It->Bounds.GetBox().ComputeSquaredDistanceToPoint(P) < R * R) UE_LOG(LogDrift, Display, TEXT("Obok: %s (%s) %s, rozmiar %s, widać %d"), *Name, *It->GetClass()->GetName(), *Mat, *(It->Bounds.GetBox().GetSize() / 100).ToCompactString(), It->IsVisible());
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CmdAgain(TEXT("drift.Again"), TEXT("Powtórzenie przejazdu, jak klawisz Backspace"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) { if (ADriftCar* C = Cast<ADriftCar>(UGameplayStatics::GetActorOfClass(W, ADriftCar::StaticClass()))) C->Again(); }));
static FAutoConsoleCommandWithWorldAndArgs CmdCam(TEXT("drift.Cam"), TEXT("Kamera do prób: 0–3 z góry, 4 za autem, 5 z maski, 6 z kabiny"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ADriftCar* C = Cast<ADriftCar>(UGameplayStatics::GetActorOfClass(W, ADriftCar::StaticClass())); C && A.Num()) C->SetCam(FCString::Atoi(*A[0])); }));
static FAutoConsoleCommandWithWorldAndArgs CmdDrive(TEXT("drift.Drive"), TEXT("Próba śladów: s;d;obrót;m/s;skręt (9: sam trzyma podane d);gaz;sekundy"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { TArray<FString> L; if (A.Num()) A[0].ParseIntoArray(L, TEXT(";")); if (L.Num() < 7) return; const auto V = [&L](int32 I) { return FCString::Atod(*L[I]); }; if (ADriftCar* C = Cast<ADriftCar>(UGameplayStatics::GetActorOfClass(W, ADriftCar::StaticClass()))) C->Demo(V(0), V(1), V(2), V(3), V(4), V(5), V(6)); }));
void ADriftCar::Say(const TCHAR* Kind, const FString& Text, double Value) 
{
	if (Events.Num() < 64) Events.Add({FName(Kind), Text, Value}); const FString K(Kind); if (drift::Sound* A = Snd()) if (K == TEXT("bonus") || K == TEXT("mult") || K == TEXT("bank") || K == TEXT("fail")) A->Ui(TCHAR_TO_UTF8(Kind));
}
void ADriftCar::Countdown() { if (drift::Sound* A = Snd()) A->Active(true); WrongT = OffHint = 0; bWasBack = bWasOff = false; Events.Reset(); Say(TEXT("reset"), FString()); LastCount = 0; if (bCountdown) CountT = 2.4; }
void ADriftCar::Rules(double Dt)
{
	const Simulation& M = Run->sim; const Car& C = M.car; const bool bBack = Run->back.On(); if (bBack && !bWasBack) { Say(TEXT("toast"), TEXT("POWRÓT NA DROGĘ")); WrongT = 0; } bWasBack = bBack; if (bBack) return;
	if (M.off) { if (!bWasOff) { bWasOff = true; OffHint = 0; WrongT = 0; } if ((OffHint -= Dt) <= 0) { OffHint = 5; const bool bPad = bMenu ? UDriftMenu::bPad : Run->hasAnalog; const FString Key = bPad ? TEXT("POZA TRASĄ \u2014 X / \u25A1: POWRÓT NA DROGĘ") : TEXT("POZA TRASĄ \u2014 R: POWRÓT NA DROGĘ"); FString Msg = UDriftMenu::T(Key); if (bPad && Msg == Key) Msg = UDriftMenu::T(TEXT("POZA TRASĄ \u2014 R: POWRÓT NA DROGĘ")).Replace(TEXT("\u2014 R"), TEXT("\u2014 X / \u25A1")); Say(TEXT("toast"), Msg); } return; } bWasOff = false;
	if (Run->mode == Mode::Endless && Run->crashes != Crashes) { Crashes = Run->crashes; Say(TEXT("toast"), UDriftMenu::T(TEXT("USZKODZENIA {0}/3")).Replace(TEXT("{0}"), *FString::FromInt(FMath::Min(3, Crashes)))); }
	const double Along = C.vx * std::sin(M.proj.h) + C.vz * std::cos(M.proj.h); WrongT = Along < -2 && C.gear > 0 ? WrongT + Dt : 0;
}
void ADriftCar::ShowCheckpoint(int32 Index, double Time)
{
	if (BestSplits.IsValidIndex(Index)) Say(TEXT("delta"), FString(), Time - BestSplits[Index]);
	if (drift::Sound* A = Snd()) A->Ui("ok");
	FString Message = UDriftMenu::T(TEXT("PUNKT KONTROLNY {0}")).Replace(TEXT("{0}"), *FString::FromInt(Index + 1));
	if (Run->mode == Mode::Time)
	{
		const int32 Ms = FMath::FloorToInt32(Time * 1000);
		Message += FString::Printf(TEXT("  %02d:%02d.%03d"), Ms / 60000, Ms / 1000 % 60, Ms % 1000);
	}
	Say(TEXT("toast"), Message);
}
void ADriftCar::Finish()
{
	const double Score = Run->score.total;
	const bool bTimed = Run->mode == Mode::Time || Run->mode == Mode::Race;
	const bool bNew = bTimed ? !Run->failed && (BestTime <= 0 || Run->time < BestTime) : Score > Best;
	if (!bMenu) if (drift::Sound* A = Snd()) A->Ui("bank");
	UE_LOG(LogDrift, Display, TEXT("Meta: wynik %.0f, czas %.3f s, rekord %.0f"), Score, Run->time, Best);
	for (const auto& V : Field) UE_LOG(LogDrift, Display, TEXT("Rywal %s: s=%.0f, czas %.2f"), UTF8_TO_TCHAR(V->name.c_str()), V->sim.s, V->time);
	const auto RecordSplits = [this]
	{
		BestSplits.Reset();
		for (double Split : Run->Splits()) BestSplits.Add(Split);
	};
	if (bMenu)
	{
		if (bNew)
		{
			Best = std::round(Score);
			BestTime = Run->time;
			RecordSplits();
		}
		if (UDriftMenu* M = UDriftMenu::Get(this)) M->CommitResult(ResultJson(!Run->failed));
		return;
	}
	if (!bNew || Run->auto_) return;
	Best = Score; BestTime = Run->time; RecordSplits();
	const FString F = FPaths::ProjectSavedDir() / TEXT("rekordy.json"); FString J; TSharedPtr<FJsonObject> O; if (!FFileHelper::LoadFileToString(J, *F) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(J), O) || !O) O = MakeShared<FJsonObject>(); const TSharedRef<FJsonObject> Q = MakeShared<FJsonObject>(); Q->SetNumberField(TEXT("score"), Score); Q->SetNumberField(TEXT("time"), Run->time); Q->SetStringField(TEXT("car"), CarId); Q->SetNumberField(TEXT("level"), Run->sim.car.level);
	TArray<TSharedPtr<FJsonValue>> A; for (double V : Run->Splits()) A.Add(MakeShared<FJsonValueNumber>(V)); Q->SetArrayField(TEXT("splits"), A); O->SetObjectField(TrackId + TEXT(":") + Order.Mode, Q); J.Reset(); FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&J)); FFileHelper::SaveStringToFile(J, *F, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
FHudState ADriftCar::Hud() const
{
	FHudState H; H.bLoading = bHold; if (!Run) return H; const Simulation& M = Run->sim; const Car& C = M.car; const Scoring& P = Run->score; const Damage& D = Run->dmg; H.Track = UTF8_TO_TCHAR(Path->def.name.c_str()); H.Score = P.total; H.Record = Best; H.Time = Run->time; H.S = M.s; H.Speed = C.speed * 3.6; H.Gear = C.gear; H.Rpm = C.rpm / C.spec->redline; H.Throttle = C.throttle; H.Brake = std::max(C.brake, C.handbrake);
	H.bDrift = P.chain > 0; H.Chain = P.chain; H.Mult = P.mult; H.Angle = P.angle / kDeg; H.Gap = P.Gap(); H.bWrong = WrongT > 1; H.bCab = CamMode == 6; H.Black = Black(); H.Flash = Flash; H.bTimed = Run->mode == Mode::Time || Run->mode == Mode::Race; H.RecordTime = BestTime; H.bEndless = Run->mode == Mode::Endless; H.Dist = Run->Distance(); if (Field.size()) H.Pos = FString::Printf(TEXT("%d/%d"), Place, int32(Field.size()) + 1); for (const auto& V : Field) H.Dots.Add({V->sim.s, FColor::FromHex(UTF8_TO_TCHAR(V->color.c_str()))}); const double W[] = {D.front, D.rear, D.left, D.right, D.heat, D.arm[0], D.arm[1], D.arm[2], D.arm[3]}; for (int32 I = 0; I < 9; I++) { H.Wear[I] = bDamaged ? W[I] : 0; H.bDamage |= H.Wear[I] > 0.03; } return H;
}
void ADriftCar::Washed()
{
	const Theme& T = Path->def.theme; Dirt = FLinearColor(0, 0, 0, 0); Wip = FLinearColor(9, 1, T.rain ? 1 : 0, 0); Wash = Muck = 0; bCleaning = bWiping = false; RainK = T.rain ? 1 : 0; if (FString S; FParse::Value(FCommandLine::Get(), TEXT("DriftDirt="), S, false)) { TArray<FString> L; S.ParseIntoArray(L, TEXT(";")); for (int32 I = 0; I < FMath::Min(4, L.Num()); I++) Dirt.Component(I) = FCString::Atof(*L[I]); Wip.A = Dirt.B; } Grimy(0);
}
/** Auto brudzi się od nawierzchni: błoto i śnieg narastają z drogą, deszcz je zmywa. Wycieraczki ruszają, gdy pada albo szyba jest brudna. */
void ADriftCar::Grimy(double Dt)
{
	const Theme& T = Path->def.theme; const Simulation& M = Run->sim; const Car& C = M.car; const float D = float(Dt), V = float(std::min(1.0, C.speed / 25) * (M.air ? 0 : 1)), Slip = float(1 + 1.5 * std::min(1.0, std::fabs(C.beta))); int32 Out = 0; for (const Wheel& W : C.wheels) Out += W.surf != 0; const bool Out2 = M.off || Out > 1, Sn = T.cover == "snow", Mud = T.cover == "mud", City = drift::BaseOf(Path->def.id) == "neon", Off = Out2 && !City; /* w mieście poza jezdnią jest chodnik, a nie ziemia */ const float Curb = Out2 && City ? 3.f : 1.f; bool Tun = false; for (const Span& Q : Path->def.tunnels) Tun |= M.s >= Q.s0 && M.s <= Q.s1; const bool Rain = T.rain && !Tun;
	double Pool = 0; for (const Wheel& W : C.wheels) Pool += W.water / 4; if (Sn) Dirt.G = FMath::Min(.92f, Dirt.G + D * V * Slip * (Off ? .05f : .014f)); else Dirt.R = FMath::Min(Mud ? 1.f : Off ? .95f : FMath::Max(Dirt.R, .3f), Dirt.R + D * V * Slip * (Mud ? .017f + .03f * float(Pool) : Off ? .09f : .0016f * Curb)); if (Rain) Dirt.R = FMath::Max(0.f, Dirt.R - D * .012f * Dirt.R);
	const float Spl = V * Slip * (Sn ? .018f : Mud ? .03f : Off ? .06f : .0012f * Curb), Wet = std::max(Rain ? 1.f : T.snowfall ? .16f : 0.f, Wash > 0 ? .6f : 0.f), Fall = Rain ? 1 : T.snowfall ? .16f : 0; Dirt.B = FMath::Min(.75f, Dirt.B + D * Spl); Wash = std::max(0., Wash - Dt); Wip.B += (Wet - Wip.B) * FMath::Min(1.f, D * (Wet > Wip.B ? 5 : 1.6f)); Wip.A = FMath::Min(.8f, Wip.A + D * Spl); Dirt.A = FMath::Max(0.f, Dirt.A - D * (.04f + Spl * 2)); Wip.R += D; Muck = Wip.A > .17f ? Muck + Dt : 0;
	if (Wip.R >= Wip.G)
	{
		if (bWiping) { Wip.A *= .3f; Dirt.A = 1; } const bool Dirty = Muck > 1 || (bCleaning && Wip.A > .03f); if (Dirty && !bCleaning && !T.rain) Wash = .9; bCleaning = Dirty; bWiping = (T.rain && Wip.B > .05f) || Dirty || (Fall > .02f && Wip.R > Wip.G + 3.5f); if (bWiping) { Wip.G = T.rain ? 1.15f : 1.35f; Wip.R = 0; if (CamMode > 3) if (drift::Sound* A = Snd()) A->Wipe(Wip.G, Wip.B); }
	}
	RainK += ((Rain ? 1.f : 0.f) - RainK) * FMath::Min(1.f, D * (Rain ? 1.4f : .12f)); /* w tunelu auto schnie powoli */ const Rgb Q = Fx && Fx->Get() ? Fx->Get()->SoilColour() : Rgb{.07f, .05f, .03f}; const float K = Mud ? 1.35f : 1, Ql = (Q.r * .3f + Q.g * .59f + Q.b * .11f) * (Mud ? .42f : 0), Qk = Mud ? .58f : 1; /* błoto na blasze jest bardziej szare niż ziemia w słońcu */ Ruts.Put(TEXT("Dirt"), Dirt); Ruts.Put(TEXT("DirtC"), FLinearColor((Q.r * Qk + Ql) * K, (Q.g * Qk + Ql) * K, (Q.b * Qk + Ql) * K, 0)); Ruts.Put(TEXT("Wip"), Wip); Ruts.Put(TEXT("Air"), FLinearColor(1, RainK, T.snowfall ? 1 : 0, FDriftQuality::PathTracing() ? -1 : FDriftQuality::LeafRays() ? 0 : 1));
}
void ADriftCar::Beams()
{
	const Theme& T = Path->def.theme; const auto P = [](double X, double Y, double Z) { return FVector(Z * 100, -X * 100, Y * 100); }; if (Heads.IsEmpty())
	{
		const auto Make = [&](const FLinearColor& C, double Reach, double Cone, double Soft, bool bShadow) { USpotLightComponent* L = NewObject<USpotLightComponent>(this); L->SetMobility(EComponentMobility::Movable); L->SetupAttachment(Model); L->SetIntensityUnits(ELightUnits::Candelas); L->SetLightColor(C); L->SetAttenuationRadius(float(Reach * 100)); L->SetOuterConeAngle(float(Cone / kDeg)); L->SetInnerConeAngle(float(Cone * (1 - Soft) / kDeg)); L->SetSourceRadius(6); L->SetCastShadows(bShadow); L->SetVolumetricScatteringIntensity(1); L->SetIntensity(0); L->RegisterComponent(); return L; };
		for (const double X : {1., -1.}) { USpotLightComponent* L = Make(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("ffe9c9"))), 60, .42, .75, T.night); const FVector A = P(X * .55, .68, Model->Zf + .02), B = P(X * .88, -.3, Model->Zf + 14); L->SetRelativeLocationAndRotation(A, (B - A).Rotation()); Heads.Add(L); }
		StopL = Make(FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("ff1a0a"))), 10, 1.3, .85, false); const FVector A = P(0, .62, Model->Zr - .1), B = P(0, -.5, Model->Zr - 4.5); StopL->SetRelativeLocationAndRotation(A, (B - A).Rotation());
	}
	const float I = float(T.headlights * 13 * 1.8); for (int32 K = 0; K < 2; K++) { const float V = Run->hurt && Run->dmg.lamp[K] ? 0 : I; if (Heads[K]->Intensity != V) Heads[K]->SetIntensity(V); } const float S = float((Model->Brake * (T.night ? 14 : 9) + (T.night ? 2 : 0)) * (CamMode > 3 ? T.night ? .3 : .1 : 1)); if (FMath::Abs(StopL->Intensity - S) > .02f) StopL->SetIntensity(S);
}
/** Wszystko, co żyje także podczas odliczania i na podglądzie: wiatr w drzewach, brud, światła, koleiny. */
void ADriftCar::Soft(double Dt) { Live(); if (Track && Air) if (const APlayerController* P = GetWorld()->GetFirstPlayerController(); P && P->PlayerCameraManager) { const FVector Eye = P->PlayerCameraManager->GetCameraLocation(); Track->Rays(Eye); Track->Lights(Eye); TArray<FDriftBreeze::FHit> Hits; if (Track->Plants.Poses.Num()) { Hits = Track->Struck; for (const auto& Q : Track->Plants.Poses) if (hyp(Q.Value.X + Eye.Y / 100, Q.Value.Z - Eye.X / 100) < 140) Hits.Add({Q.Value.X, Q.Value.Z, Q.Value.Q, Q.Value.Tall}); } Track->Forest.Step(*Air, Eye, P->PlayerCameraManager->GetCameraRotation().Vector(), Hits.Num() ? Hits : Track->Struck); } Grimy(Dt); Beams(); if (!Ruts.bOn) return; Ruts.Car(0, Run->sim); for (int32 I = 0; I < int32(Field.size()); I++) Ruts.Car(I + 1, Field[I]->sim); Ruts.Flush(Run->sim.car.x, Run->sim.car.z, Dt); }
void ADriftCar::Show(double Dt) { Model->Pose(Low(View, 0, Run->sim, Dt), Run->sim.car, &Run->dmg, Dt, Clock); if (Cabin) Cabin->Update(Run->sim.car, Run->dmg, Wip, Dt, Inside(), bCut || Dt <= 0); }
bool ADriftCar::Inside() const { return CamMode == 6 && Watch.IsZero() && CVarEye.GetValueOnGameThread().IsEmpty(); }
/** Kamera do oglądania z bliska: "s,d,h,s2,d2,h2,fov" to miejsce oka i punkt, na który patrzy (metry wzdłuż trasy, w bok od osi i nad ziemią). */
void ADriftCar::Camera(double Dt, bool bSnap)
{
	bCut = false; if (const FString E = CVarEye.GetValueOnGameThread(); E.StartsWith(TEXT("a;"))) { TArray<FString> L; E.ParseIntoArray(L, TEXT(";")); if (L.Num() >= 7) { const auto At = [&](int32 I) { const double F = FCString::Atod(*L[I]), Q = FCString::Atod(*L[I + 1]), H = FCString::Atod(*L[I + 2]), Sn = std::sin(View.yaw), Cs = std::cos(View.yaw), X = View.x + Sn * F + Cs * Q, Z = View.z + Cs * F - Sn * Q; const Proj P = Path->Project(X, Z, Run->sim.s); return DriftSpace::Pos(X, (std::fabs(P.d) < P.hw ? P.y : Ground->GroundAt(X, Z)) + H, Z); }; const FVector A = At(1); Cam->SetWorldLocationAndRotation(A, (At(4) - A).Rotation()); Cam->SetFieldOfView(L.Num() > 7 ? FCString::Atod(*L[7]) : 60); return; } }
	if (const FString E = CVarEye.GetValueOnGameThread(); !E.IsEmpty()) { TArray<FString> L; E.ParseIntoArray(L, TEXT(";")); if (L.Num() >= 6) { const auto V = [&L](int32 I) { return FCString::Atod(*L[I]); }; const auto At = [&](int32 I) { const Proj P = Path->At(V(I)); const double X = P.cx + P.lx * V(I + 1), Z = P.cz + P.lz * V(I + 1), Y = std::fabs(V(I + 1)) < P.hw ? P.cy : Ground->GroundAt(X, Z); return DriftSpace::Pos(X, Y + V(I + 2), Z); }; const FVector A = At(0); Cam->SetWorldLocationAndRotation(A, (At(3) - A).Rotation()); Cam->SetFieldOfView(L.Num() > 6 ? V(6) : 60); return; } }
	// przestawienie auta to cięcie kamery: bez tego wygładzanie i rozmycie mieszałyby stare miejsce z nowym
	if (bSnap) if (const APlayerController* Pc = Cast<APlayerController>(GetController())) if (Pc->PlayerCameraManager) Pc->PlayerCameraManager->SetGameCameraCutThisFrame();
	if (!Watch.IsZero() && bRide) { const FVector O = GetActorLocation(), At = O + FRotator(0, GetActorRotation().Yaw, 0).RotateVector(Watch); Cam->SetWorldLocationAndRotation(At, (O + FRotator(0, GetActorRotation().Yaw, 0).RotateVector(FVector(Watch.X * .45, Watch.Y * .3, 55)) - At).Rotation()); Cam->SetFieldOfView(50); if (bSnap) Cam->NotifyCameraCut(); return; }
	if (!Watch.IsZero()) { Cam->SetWorldLocationAndRotation(Watch, ((Look.IsZero() ? GetActorLocation() + FVector(0, 0, 60) : Look) - Watch).Rotation()); Cam->SetFieldOfView(62); if (bSnap) Cam->NotifyCameraCut(); return; }
	Reveal(Dt, bSnap); if (CamMode < 4) High(Dt, bSnap); else Low(Dt, bSnap); FDriftGrade::bCab = Inside(); FDriftGrade::Motion(Cam->PostProcessSettings, smooth(12, 50, Run->sim.car.speed)); FDriftGrade::Focus(Cam->PostProcessSettings, Inside() ? 2500 : 0, 9); /* z kabiny ostra jest droga, a deska i słupki lekko miękną */ if (bSnap) Cam->NotifyCameraCut();
}
/** Z góry auto i droga przed nim są zawsze widoczne: okno (Shaders/Cut.ush) jedzie z autem, a im szybciej, tym sięga dalej do przodu. */
void ADriftCar::Reveal(double Dt, bool bSnap)
{
	if (!Track) return; if (!bHold && !bFreeze && Clock > 2) Track->Rehearse(this); const bool bTop = CamMode < 4; Track->Cutaway(bWarmUp ? WarmCam < 4 : bTop, DriftSpace::Pos(Run->sim.car.x, Run->sim.car.y, Run->sim.car.z)); FDriftGrade::bTop = bTop; FDriftQuality::Above(bTop, false, CamMode == 6); if (bTop != bAbove) { bAbove = bTop; FDriftGrade::Clear(GetWorld(), bTop); } if (!bTop) return; if (!CutSet) CutSet = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Drift/Materials/MPC_Cut.MPC_Cut")); if (!CutSet) return;
	const double Sp = Run->sim.car.speed; const Proj P = Path->At(Run->sim.s); CutH = bSnap ? P.h : CutH + wrapPi(P.h - CutH) * (1 - std::exp(-Dt * 4)); const FVector D = DriftSpace::Dir(std::sin(CutH), 0, std::cos(CutH)), A = DriftSpace::Pos(View.x, View.y, View.z);
	UKismetMaterialLibrary::SetVectorParameterValue(GetWorld(), CutSet, TEXT("Cut"), FLinearColor(float(A.X), float(A.Y), float(A.Z), float(24 + Sp * .45))); UKismetMaterialLibrary::SetVectorParameterValue(GetWorld(), CutSet, TEXT("CutD"), FLinearColor(float(D.X), float(D.Y), float(5 + Sp * .35), float(P.hw + 3.5)));
}
/** Kamery z góry: src/game/race.js, aim. */
void ADriftCar::High(double Dt, bool bSnap)
{
	static const struct { double D, P, F; bool Rot; } K[] = {{56, 42, 30, false}, {40, 38, 32, false}, {78, 55, 29, false}, {32, 26, 38, true}}; const auto& M = K[CamMode]; const Car& C = Run->sim.car; const drift::Track& P = *Path; const double Sp = C.speed, As = Aspect(), S = Run->sim.s; const auto Dm = [&](double& V, double To, double R) { V = bSnap ? To : damp(V, To, R, Dt); };
	TopSp = bSnap ? 0 : damp(TopSp, Sp, 1.6, Dt); const double Zoom = 1 + .2 * smooth(14, 48, TopSp), Pf = clampd(1.5 / As, 1, 1.45); Dm(TopD, M.D, 3); Dm(TopP, M.P, 3);
	// wyprzedzenie: mieszanka wektora prędkości i dalszego przebiegu drogi
	const int32 I = FMath::Clamp(int32(jsRound(S + 7 + TopSp * 1.05)), 0, P.Length() - 1); double Lx = C.vx * .27 + (P.x[I] - View.x) * .34, Lz = C.vz * .27 + (P.z[I] - View.z) * .34; if (const double L = hyp(Lx, Lz); L > 14) { Lx *= 14 / L; Lz *= 14 / L; } Dm(TopLx, Lx, 2.3); Dm(TopLz, Lz, 2.3);
	const double Az = M.Rot ? P.h[FMath::Clamp(int32(jsRound(S + 6 + Sp * .5)), 0, P.Length() - 1)] + kPi : kPi / 4; TopAz += wrapPi(Az - TopAz) * (bSnap ? 1 : 1 - std::exp(-Dt * (M.Rot ? 1.25 : 3)));
	const FVector To(View.x + TopLx, View.y + .6, View.z + TopLz); if (bSnap) TopAt = To; else { const double Q = 1 - std::exp(-Dt * 9); TopAt.X += (To.X - TopAt.X) * Q; TopAt.Z += (To.Z - TopAt.Z) * Q; TopAt.Y += (To.Y - TopAt.Y) * (1 - std::exp(-Dt * 5)); }
	Shake = std::max(0.0, Shake - Dt * 3.2); const double Sh = Opt.bShake ? Shake * Shake * .4 + .03 * smooth(20, 58, Sp) : 0, T = Clock * 34, Pr = TopP * kDeg, D = TopD * Zoom * Pf; Dm(TopF, M.F, 3); const double Fov = TopF + (M.Rot ? 9 : 3) * smooth(12, 48, TopSp);
	const FVector At = DriftSpace::Pos(TopAt.X + std::sin(TopAz) * std::cos(Pr) * D + std::sin(T * 1.1) * Sh, TopAt.Y + std::sin(Pr) * D + std::sin(T * 1.7) * Sh, TopAt.Z + std::cos(TopAz) * std::cos(Pr) * D + std::cos(T * 1.3) * Sh), Look = DriftSpace::Pos(TopAt.X + std::sin(T * 1.1) * Sh * .6, TopAt.Y, TopAt.Z + std::cos(T * 1.3) * Sh * .6);
	Cam->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromXZ(Look - At, FVector::UpVector).ToQuat()); Cam->SetFieldOfView(2 * std::atan(std::tan(Fov * kDeg / 2) * As) / kDeg);
}
/** Kamery z poziomu drogi: za autem, na masce i na wysokości oczu kierowcy. */
void ADriftCar::Low(double Dt, bool bSnap)
{
	const bool bChase = CamMode == 4, bHood = CamMode == 5; const Car& C = Run->sim.car; const double Sp = C.speed, Fov0 = bChase ? 54 : bHood ? 58 : 57, As = Aspect(), Narrow = clampd(1.6 / As, 1, 1.35); const auto K = [&](double R) { return bSnap ? 1 : 1 - std::exp(-Dt * R); }; const bool Back = C.gear < 0 || C.vx * std::sin(View.yaw) + C.vz * std::cos(View.yaw) < -1;
	const double Slip = Sp > 4 && !Back ? clampd(wrapPi(std::atan2(C.vx, C.vz) - View.yaw), -1.1, 1.1) : 0, Sh = Opt.bShake ? Shake * Shake * 0.09 : 0, T = Clock * 34; /* do 12 Hz: szybsze drganie przy 45–60 FPS zamienia się w szarpnięcia co klatkę i psuje generowane klatki */ Shake = std::max(0.0, Shake - Dt * 3.2);
	const double A = bSnap ? 0 : clampd((Sp - CamSp) / std::max(Dt, 1.0 / 240), -14, 12); CamSp = Sp; CamAc = bSnap ? 0 : CamAc + (A - CamAc) * K(4); const double Lat = bSnap || Back ? 0 : clampd(C.r * Sp, -12, 12); CamLat = bSnap ? 0 : CamLat + (Lat - CamLat) * K(3.2);
	bool Rough = C.road->loose != 0; for (const Wheel& W : C.wheels) Rough |= W.surf != 0; double Stony = 0; for (int32 I = 0; I < 4; I++) if (const Surface* K2 = Run->sim.env.kind[I]) Stony += K2->bump * .25; const double Buzz = Opt.bShake ? 1.7 * smooth(9, 50, Sp) * (Rough ? 1.7 : 1) + Stony * .30 * smooth(2, 13, Sp) : 0, N1 = std::sin(T * 1.13) * 0.6 + std::sin(T * 1.91 + 1) * 0.4, N2 = std::sin(T * 1.37 + 2) * 0.55 + std::sin(T * 2.23) * 0.45;
	if (bChase)
	{
		// kamera patrzy między kierunkiem jazdy a przodem auta, więc w drifcie widać i bok, i zakręt
		// przy dachowaniu kamera trzyma środek auta i kierunek lotu, zamiast kręcić się razem z nadwoziem
		double Vx = View.x, Vy = View.y, Vz = View.z, Head = View.yaw, Turn = Slip * 0.62, Up = 1; if (View.full) { const V3 U = View.q.Turn({0, 1, 0}); Up = U.y; Vx += U.x * .5; Vy += U.y * .5 - .5; Vz += U.z * .5; if (Up < .8) { const double W = smooth(.8, .45, Up); Turn *= 1 - W; Head = bSnap ? Head : CamYaw + wrapPi(Head - CamYaw) * (1 - W) + (Sp > 3 ? wrapPi(std::atan2(C.vx, C.vz) - CamYaw) * W : 0); } }
		CamG = bSnap ? clampd(View.pitch, -.5, .5) : CamG + (clampd(View.pitch, -.5, .5) * smooth(.45, .8, Up) - CamG) * K(View.full ? 7 : 60);
		CamYaw = bSnap ? View.yaw : CamYaw + wrapPi(Head + Turn - CamYaw) * K(5.2); const double Sn = std::sin(CamYaw), Cs = std::cos(CamYaw); CamF = damp(bSnap ? Fov0 : CamF, Fov0 + 26 * smooth(4, 46, Sp) + clampd(CamAc, -8, 8) * 0.7, 4, Dt);
		const double Wide = std::tan(Fov0 * kDeg / 2) / std::tan(CamF * kDeg / 2), D = (4.9 + (Model->Zf - Model->Zr) * 0.18 + clampd(CamAc * 0.115, -0.9, 0.95)) * mix(1, Wide, 0.62) * Narrow, Grade = std::tan(CamG) * std::cos(View.yaw - CamYaw);
		const double X = Vx - Sn * D, Z = Vz - Cs * D, Want = std::max(Vy + 1.62 - 0.52 * smooth(6, 40, Sp) /* im niżej, tym szybciej ucieka droga */ - Grade * D * 0.75, Ground->GroundAt(X, Z) + 0.65); CamY = bSnap ? Want : CamY + (Want - CamY) * K(9);
		const FVector At = DriftSpace::Pos(X + std::sin(T * 1.1) * Sh * 2 + Cs * N1 * Buzz * 0.012, CamY + std::sin(T * 1.7) * Sh * 2 + N2 * Buzz * 0.014, Z - Sn * N1 * Buzz * 0.012), To = DriftSpace::Pos(Vx + Sn * 3.2, Vy + 0.86 + Grade * 3.2 + N2 * Buzz * 0.007, Vz + Cs * 3.2); const double Tilt = CamLat * 0.0042;
		Cam->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromXZ(To - At, DriftSpace::Dir(Cs * Tilt, 1, -Sn * Tilt)).ToQuat());
	}
	else
	{
		// oko przyczepione do nadwozia: nurkuje i przechyla się razem z nim
		CamLook = bSnap ? 0 : CamLook + (Slip * (bHood ? .22 : .42) - CamLook) * K(4.5); CamSway = bSnap ? 0 : CamSway + (C.ty * (bHood ? 0 : .0032) - CamSway) * K(6); FVector E = bHood ? Model->Hood : Model->Eye; E.Z += Model->Zo; if (!bHood) { E.X += CamSway; E.Z -= C.tx * .002; } E.X += std::sin(T * 1.3) * Sh + N1 * Buzz * (bHood ? .004 : .0022); E.Y += std::sin(T * 1.9) * Sh + N2 * Buzz * (bHood ? .006 : .0032);
		const double Pt = bHood ? -.075 : -.085; const FTransform& M = Model->Shell->GetComponentTransform(); const FVector At = M.TransformPosition(DriftSpace::Pos(E.X, E.Y, E.Z)), To = M.TransformPosition(DriftSpace::Pos(E.X + std::sin(CamLook) * std::cos(Pt), E.Y + std::sin(Pt), E.Z + std::cos(CamLook) * std::cos(Pt))), Up = FMath::Lerp(M.GetUnitAxis(EAxis::Z), FVector::UpVector, .35 * smooth(.2, .8, M.GetUnitAxis(EAxis::Z).Z)).GetSafeNormal();
		Cam->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromXZ(To - At, Up).ToQuat()); CamF = damp(bSnap ? Fov0 : CamF, Fov0 + (bHood ? 24 : 14) * smooth(5, 46, Sp), 3.5, Dt);
	}
	// w oryginale kąt widzenia jest pionowy, w silniku poziomy
	Cam->SetFieldOfView(2 * std::atan(std::tan(CamF * (Narrow > 1 ? 1.12 : 1) * kDeg / 2) * As) / kDeg);
}
