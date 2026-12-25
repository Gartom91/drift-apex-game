// Osobny moduł, bo musi wczytać się przed resztą gry (LoadingPhase: PreLoadingScreen w DriftApex.uproject).
#include "DriftSplash.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Misc/CoreMisc.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
void SDriftSplash::Construct(const FArguments&) { SetCanTick(false); RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDriftSplash::Again)); }
int32 SDriftSplash::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
	// miejsca i wielkości jak w menu.css: margines 7% wysokości i 6% szerokości, napis 11% wysokości, najwyżej 120 punktów
	const FVector2f S = FVector2f(G.GetLocalSize()); const FSlateBrush* B = FCoreStyle::Get().GetBrush("GenericWhiteBox"); const float Px = FMath::Clamp(S.Y * .11f, 44.f, 120.f), X = S.X * .06f, Y = S.Y * .93f; const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Drift/Fonts/"));
	const auto Box = [&](float X0, float Y0, float W, float H, const FLinearColor& C) { FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X0, Y0))), B, ESlateDrawEffect::None, C); };
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(255, 90, 31)); Box(0, 0, S.X, S.Y, FLinearColor::FromSRGBColor(FColor(11, 12, 14))); Layer++;
	// pasek bez liczby: na tym etapie nie wiadomo, ile zostało, więc pokazuje tylko, że gra pracuje
	const float W = S.X * .88f, U = float(FMath::Fmod(FPlatformTime::Seconds() * .55, 1.0)), A = FMath::Max(0.f, U * 1.3f - .3f), E = FMath::Min(1.f, U * 1.3f); Box(X, Y, W, 4, FLinearColor(1, 1, 1, .11f)); Box(X + W * A, Y, W * (E - A), 4, Orange);
	const FSlateFontInfo F(Dir + TEXT("saira-condensed-800.ttf"), Px * .75f); const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); float At = X;
	for (const auto& [T, C] : {MakeTuple(FString(TEXT("DRIFT ")), FLinearColor::White), MakeTuple(FString(TEXT("//")), Orange), MakeTuple(FString(TEXT(" APEX")), FLinearColor::White)}) { const FVector2f Q = FVector2f(M->Measure(T, F)); FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Q, FSlateLayoutTransform(FVector2f(At, Y - 34 - Q.Y))), T, F, ESlateDrawEffect::None, C); At += Q.X; }
	return Layer;
}
class FDriftSplashModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		if (IsRunningCommandlet() || IsRunningDedicatedServer() || GIsEditor || !FApp::CanEverRender() || !IsMoviePlayerEnabled()) return;
		FLoadingScreenAttributes A; A.bAutoCompleteWhenLoadingCompletes = true; A.bMoviesAreSkippable = false; A.WidgetLoadingScreen = SNew(SDriftSplash); GetMoviePlayer()->SetupLoadingScreen(A);
	}
	virtual bool IsGameModule() const override { return true; }
};
IMPLEMENT_GAME_MODULE(FDriftSplashModule, DriftSplash);
