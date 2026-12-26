// Osobny moduł, bo musi wczytać się przed resztą gry (LoadingPhase: PreLoadingScreen w DriftApex.uproject).
#include "DriftSplash.h"
#include "Fonts/CompositeFont.h"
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
void SDriftSplash::Construct(const FArguments&) { SetCanTick(false); bActive = true; Timer = RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDriftSplash::Again)); }
void SDriftSplash::Stop() { bActive = false; if (const TSharedPtr<FActiveTimerHandle> H = Timer.Pin()) UnRegisterActiveTimer(H.ToSharedRef()); Timer.Reset(); }
void SDriftSplash::Fail(const FString& Title, const FString& Hint)
{
	ErrorTitle = Title; ErrorHint = Hint;
	if (!MsgFont)
	{
		const FString F = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Drift/Fonts/barlow-condensed-600"));
		TSharedPtr<FStandaloneCompositeFont> C = MakeShared<FStandaloneCompositeFont>(NAME_None, F + TEXT(".ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
		FCompositeSubFont X; X.Typeface.AppendFont(NAME_None, F + TEXT("-ext.ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
		X.CharacterRanges.Add(FInt32Range(FInt32RangeBound::Inclusive(0x100), FInt32RangeBound::Inclusive(0x2BA)));
		C->SubTypefaces.Add(MoveTemp(X)); MsgFont = C;
	}
	Stop(); Invalidate(EInvalidateWidgetReason::Paint);
}
void SDriftSplash::Retry()
{
	ErrorTitle.Reset(); ErrorHint.Reset(); bActive = true;
	if (!Timer.IsValid()) Timer = RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDriftSplash::Again));
	Invalidate(EInvalidateWidgetReason::Paint);
}
EActiveTimerReturnType SDriftSplash::Again(double, float) { if (!bActive || !GetVisibility().IsVisible()) { Timer.Reset(); return EActiveTimerReturnType::Stop; } return EActiveTimerReturnType::Continue; }
int32 SDriftSplash::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
	// miejsca i wielkości jak w menu.css: margines 7% wysokości i 6% szerokości, napis 11% wysokości, najwyżej 120 punktów
	const FVector2f S = FVector2f(G.GetLocalSize()); const FSlateBrush* B = FCoreStyle::Get().GetBrush("GenericWhiteBox"); const float Px = FMath::Clamp(S.Y * .11f, 44.f, 120.f), X = S.X * .06f, Y = S.Y * .93f; const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Drift/Fonts/"));
	const auto Box = [&](float X0, float Y0, float W, float H, const FLinearColor& C) { FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X0, Y0))), B, ESlateDrawEffect::None, C); };
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(255, 90, 31)); Box(0, 0, S.X, S.Y, FLinearColor::FromSRGBColor(FColor(11, 12, 14))); Layer++;
	// pasek bez liczby: na tym etapie nie wiadomo, ile zostało, więc pokazuje tylko, że gra pracuje
	const float W = S.X * .88f, U = float(FMath::Fmod(FPlatformTime::Seconds() * .55, 1.0)), A = FMath::Max(0.f, U * 1.3f - .3f), E = FMath::Min(1.f, U * 1.3f); Box(X, Y, W, 4, FLinearColor(1, 1, 1, .11f));
	if (ErrorTitle.IsEmpty()) Box(X + W * A, Y, W * (E - A), 4, Orange);
	else Box(X, Y, W, 4, FLinearColor::FromSRGBColor(FColor(0xd4, 0x2a, 0x1e)));
	const FSlateFontInfo F(Dir + TEXT("saira-condensed-800.ttf"), Px * .75f); const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); float At = X; float TitleY = Y - 34;
	if (!ErrorTitle.IsEmpty() && MsgFont)
	{
		const float Mp = FMath::Clamp(S.Y * .028f, 16.f, 26.f), Hp = FMath::Clamp(S.Y * .022f, 14.f, 20.f);
		const FSlateFontInfo Fm(MsgFont, Mp * .75f), Fh(MsgFont, Hp * .75f);
		const FVector2f Qh = ErrorHint.IsEmpty() ? FVector2f::ZeroVector : FVector2f(M->Measure(ErrorHint, Fh)), Qm = FVector2f(M->Measure(ErrorTitle, Fm));
		float MsgY = Y - 18;
		if (!ErrorHint.IsEmpty()) { MsgY -= Qh.Y; FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Qh, FSlateLayoutTransform(FVector2f(X, MsgY))), ErrorHint, Fh, ESlateDrawEffect::None, FLinearColor::FromSRGBColor(FColor(0xc0, 0xc4, 0xca))); MsgY -= 8; }
		MsgY -= Qm.Y; FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Qm, FSlateLayoutTransform(FVector2f(X, MsgY))), ErrorTitle, Fm, ESlateDrawEffect::None, FLinearColor::White);
		TitleY = MsgY - 18;
	}
	for (const auto& [T, C] : {MakeTuple(FString(TEXT("DRIFT ")), FLinearColor::White), MakeTuple(FString(TEXT("//")), Orange), MakeTuple(FString(TEXT(" APEX")), FLinearColor::White)}) { const FVector2f Q = FVector2f(M->Measure(T, F)); FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Q, FSlateLayoutTransform(FVector2f(At, TitleY - Q.Y))), T, F, ESlateDrawEffect::None, C); At += Q.X; }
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
