#include "DriftHud.h"
#include "Drift/Track.h"
#include "DriftMenu.h"
#include "DriftQuality.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TextureResource.h"
#include <cmath>

namespace
{
	const FColor Orange(0xff, 0x5a, 0x1f), White(255, 255, 255), Ink(0x0b, 0x0c, 0x0e), Soft(0xd4, 0xd7, 0xdc), Mute(0xc0, 0xc4, 0xca), Red(0xff, 0x3b, 0x30), Bad(0xff, 0x4a, 0x3d);
	double Safe(double V, double Def = 0.) { return std::isfinite(V) ? V : Def; }
	FColor A(FColor C, double K) { C.A = uint8(FMath::RoundToInt32(C.A * FMath::Clamp(Safe(K), 0., 1.))); return C; }
	double Cl(double Lo, double V, double Hi) { return std::isfinite(V) ? FMath::Clamp(V, Lo, Hi) : Lo; }
	/** Krzywa „ease” z CSS: cubic-bezier(.25,.1,.25,1). */
	double Ease(double X) { if (std::isnan(X)) return 0.; X = FMath::Clamp(X, 0., 1.); double T = X; for (int32 I = 0; I < 6; I++) { const double U = 1 - T, F = 3 * U * U * T * .25 + 3 * U * T * T * .25 + T * T * T - X, Q = 3 * U * U * .25 + 3 * T * T * .75; T = FMath::Clamp(T - F / FMath::Max(Q, 1e-5), 0., 1.); } const double U = 1 - T; return 3 * U * U * T * .1 + 3 * U * T * T + T * T * T; }
	/** Tysiące oddziela wąski odstęp, jak fmtInt w grze. */
	FString Int(double V) { if (!std::isfinite(V)) return TEXT("0"); FString S = FString::Printf(TEXT("%lld"), int64(FMath::Clamp(std::floor(V + .5), -9e18, 9e18))); const int32 From = S.StartsWith(TEXT("-")) ? 1 : 0; for (int32 I = S.Len() - 3; I > From; I -= 3) S.InsertAt(I, TCHAR(0x2009)); return S; }
	FString Clock(double T) { if (!std::isfinite(T) || T <= 0) return TEXT("--:--.---"); T = FMath::Min(T, 3599999.999); const int32 M = int32(T / 60); return FString::Printf(TEXT("%02d:%02d.%03d"), M, int32(std::fmod(T, 60.)), int32(std::fmod(T * 1000, 1000.))); }
	TSharedPtr<const FCompositeFont> Font(const TCHAR* Family, int32 Weight, bool bKana)
	{
		const FString F = FPaths::ProjectContentDir() / FString::Printf(TEXT("Drift/Fonts/%s-%d"), Family, Weight); TSharedPtr<FStandaloneCompositeFont> C = MakeShared<FStandaloneCompositeFont>(NAME_None, F + TEXT(".ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
		FCompositeSubFont X; X.Typeface.AppendFont(NAME_None, F + TEXT("-ext.ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad); for (const auto& R : {TPair<int32, int32>(0x100, 0x2BA), TPair<int32, int32>(0x1E00, 0x1E9F), TPair<int32, int32>(0x20A0, 0x20C0)}) X.CharacterRanges.Add(FInt32Range(FInt32RangeBound::Inclusive(R.Key), FInt32RangeBound::Inclusive(R.Value))); C->SubTypefaces.Add(MoveTemp(X));
		// cyrylica, japoński, chiński i koreański: czcionki Windows, po które sięga też przeglądarka w pierwotnej grze; brakujących znaków szuka dalej silnik
		const FString W = FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts"); const auto Sub = [&](std::initializer_list<const TCHAR*> Files, std::initializer_list<TPair<int32, int32>> Ranges, const TCHAR* Cultures) { for (const TCHAR* N : Files) if (const FString P = W / N; FPaths::FileExists(P)) { FCompositeSubFont S; S.Typeface.AppendFont(NAME_None, P, EFontHinting::None, EFontLoadingPolicy::LazyLoad); S.Cultures = Cultures; for (const auto& R : Ranges) S.CharacterRanges.Add(FInt32Range(FInt32RangeBound::Inclusive(R.Key), FInt32RangeBound::Inclusive(R.Value))); C->SubTypefaces.Add(MoveTemp(S)); return; } };
		Sub({TEXT("ARIALNB.TTF"), TEXT("bahnschrift.ttf"), TEXT("segoeuib.ttf")}, {{0x400, 0x52F}}, TEXT("")); Sub({TEXT("malgunbd.ttf"), TEXT("malgun.ttf")}, {{0x1100, 0x11FF}, {0x3130, 0x318F}, {0xAC00, 0xD7AF}}, TEXT("")); Sub({TEXT("YuGothB.ttc"), TEXT("msgothic.ttc"), TEXT("msyhbd.ttc")}, {{0x3040, 0x30FF}, {0x31F0, 0x31FF}, {0xFF00, 0xFFEF}}, TEXT("")); Sub({bKana ? TEXT("YuGothB.ttc") : TEXT("msyhbd.ttc"), TEXT("msyh.ttc"), TEXT("msgothic.ttc")}, {{0x3000, 0x303F}, {0x3400, 0x4DBF}, {0x4E00, 0x9FFF}}, TEXT("")); Sub({TEXT("seguisym.ttf"), TEXT("segoeui.ttf")}, {{0x25A0, 0x25FF}, {0x2700, 0x27BF}}, TEXT("")); return C;
	}
}
enum EFace { S600, S700, S800, B500, B600 };
/** Pióro w pikselach CSS: tekst ustawiany linią pisma, wielokąty z wygładzoną krawędzią, cień napisów jak text-shadow. */
struct SDriftHud::FPen
{
	const SDriftHud& H; const FGeometry& G; FSlateWindowElementList& Out; int32 Layer; float Dpi; FSlateResourceHandle Dot; mutable TArray<FSlateVertex> V; mutable TArray<SlateIndex> I;
	FPen(const SDriftHud& H, const FGeometry& G, FSlateWindowElementList& O, int32 L) : H(H), G(G), Out(O), Layer(L), Dpi(FMath::Max(float(Safe(G.GetAccumulatedLayoutTransform().GetScale(), 1.)), .01f)) { Dot = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush")); }
	static constexpr double Slant = .25; // sztuczna kursywa Chromium: 1/4
	FSlateFontInfo Face(int32 F, double Px) const { return FSlateFontInfo(F < 3 ? H.Saira[F] : H.Barlow[F - 3], float(Px * .75)); }
	/** Pełne składanie tekstu z podcinaniem par liter, jak w przeglądarce; zwykły zapis tekstu w Slate je pomija. */
	FShapedGlyphSequenceRef Shape(int32 F, double Px, const FString& T) const { return FSlateApplication::Get().GetRenderer()->GetFontCache()->ShapeUnidirectionalText(T, Face(F, Px), Dpi, TextBiDi::ETextDirection::LeftToRight, ETextShapingMethod::FullShaping); }
	// wąskiego odstępu nie ma w kroju, więc przeglądarka przyjmuje 1/5 em i tu jest tak samo
	double Wide(int32 F, double Px, const FString& T) const { if (int32 At; T.FindChar(TCHAR(0x2009), At)) return Wide(F, Px, T.Left(At)) + Px * .2 + Wide(F, Px, T.Mid(At + 1)); return Shape(F, Px * 4, T)->GetMeasuredWidth() / (4 * Dpi); }
	/** Odległość górnej krawędzi wiersza o wysokości Line od linii pisma, liczona tak jak w przeglądarce. */
	static double Base(int32 F, double Px, double Line) { const double Up = F < 3 ? 1.135 : 1.0, Dn = F < 3 ? .439 : .2; const double Asc = std::round(Up * Px), Des = std::round(Dn * Px); return std::floor((Line - Asc - Des) / 2) + Asc; }
	static double Normal(int32 F, double Px) { return F < 3 ? std::round(1.135 * Px) + std::round(.439 * Px) : std::round(Px) + std::round(.2 * Px); }
	/** Małe napisy rysuję w podwójnej rozdzielczości i zmniejszam o połowę: silnik zaokrągla szerokość liter do pikseli, a przeglądarka nie. */
	void Raw(const FShapedGlyphSequenceRef& Q, float Big, double X, double Y, const FColor& C, double Skew, double Scale, FVector2D Pivot) const
	{
		const float Up = (Q->GetMaxTextHeight() + Q->GetTextBaseline()) / Dpi; const FVector2f At(X, Y - Up), Size(8000, 400);
		// pochylenie i zmniejszenie wokół początku linii pisma, skala animacji wokół wskazanego punktu
		const float K = -float(Skew); const FVector2f P(Pivot.X - At.X, Pivot.Y - At.Y); FTransform2f Z = ::Concatenate(FTransform2f(FVector2f(0, -Up)), FTransform2f(FMatrix2x2f(1 / Big, 0, K / Big, 1 / Big)), FTransform2f(FVector2f(0, Up))); if (Scale != 1) Z = ::Concatenate(Z, ::Concatenate(FTransform2f(FVector2f(-P.X, -P.Y)), FTransform2f(float(Scale)), FTransform2f(P)));
		FSlateDrawElement::MakeShapedText(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(At), Z, FVector2f(0, 0)), Q, ESlateDrawEffect::None, FLinearColor::FromSRGBColor(C), FLinearColor::Transparent);
	}
	void Text(int32 F, double Px, const FString& T, double X, double BaseY, const FColor& C, double Alpha = 1, bool bItalic = false, bool bShadow = true, double Scale = 1, FVector2D Pivot = FVector2D::ZeroVector, double Skew = -1, double Spacing = 0)
	{
		if (Spacing != 0)
		{
			for (int32 J = 0, Idx = 0, Len = 1; J < T.Len(); J += Len, Idx++) { Len = J + 1 < T.Len() && T[J] >= 0xD800 && T[J] <= 0xDBFF && T[J + 1] >= 0xDC00 && T[J + 1] <= 0xDFFF ? 2 : 1; Text(F, Px, T.Mid(J, Len), X + Wide(F, Px, T.Left(J + Len)) - Wide(F, Px, T.Mid(J, Len)) + Idx * Spacing, BaseY, C, Alpha, bItalic, bShadow, Scale, Pivot, Skew); }
			return;
		}
		if (int32 At; T.FindChar(TCHAR(0x2009), At)) { Text(F, Px, T.Left(At), X, BaseY, C, Alpha, bItalic, bShadow, Scale, Pivot, Skew); Text(F, Px, T.Mid(At + 1), X + Wide(F, Px, T.Left(At)) + Px * .2, BaseY, C, Alpha, bItalic, bShadow, Scale, Pivot, Skew); return; }
		if (T.IsEmpty() || !std::isfinite(Alpha) || Alpha <= .003) return; const double K = Skew >= 0 ? Skew : bItalic ? Slant : 0;
		const float Big = Px < 40 ? 2 : 1; const FShapedGlyphSequenceRef Q = Shape(F, Px * Big, T);
		if (bShadow)
		{
			// lżejszy cień (6 zamiast 25 rysowań, −76%): ciasna kontrastowa obwódka + miękki cień pod spodem, czytelny także na śniegu
			const double S = Cl(1., Px / 32., 1.8), R1 = 1.3 * S, R2 = 3.2 * S, Y1 = .5 * S, Y2 = 1.2 * S;
			static const double D1[4][2] = {{-.707, -.707}, {.707, -.707}, {.707, .707}, {-.707, .707}}, D2[2][2] = {{-.707, .707}, {.707, .707}};
			for (const auto& O : D2) Raw(Q, Big, X + O[0] * R2, BaseY + Y2 + O[1] * R2, A(FColor::Black, .22 * Alpha), K, Scale, Pivot);
			for (const auto& O : D1) Raw(Q, Big, X + O[0] * R1, BaseY + Y1 + O[1] * R1, A(FColor::Black, .42 * Alpha), K, Scale, Pivot);
			Layer++;
		}
		Raw(Q, Big, X, BaseY, A(C, Alpha), K, Scale, Pivot); if (Big > 1) Raw(Q, Big, X, BaseY, A(C, Alpha * .45), K, Scale, Pivot); // Chromium pogrubia krawędzie małego pisma
	}
	TArray<FString> Wrap(int32 F, double Px, const FString& T, double MaxW) const
	{
		TArray<FString> Lines; if (T.IsEmpty() || !std::isfinite(MaxW) || MaxW <= Px) { Lines.Add(T); return Lines; }
		const auto IsHigh = [](TCHAR Ch) { return Ch >= 0xD800 && Ch <= 0xDBFF; };
		const auto IsLow = [](TCHAR Ch) { return Ch >= 0xDC00 && Ch <= 0xDFFF; };
		const auto Step = [&](const FString& S, int32 I) { return I + (I + 1 < S.Len() && IsHigh(S[I]) && IsLow(S[I + 1]) ? 2 : 1); };
		const auto IsWideBreak = [&](TCHAR Ch) { return Ch >= 0x2E80 && !IsLow(Ch) && Ch != 0x3001 && Ch != 0x3002 && Ch != 0xFF0C && Ch != 0xFF0E; };
		FString Cur; int32 Pos = 0;
		while (Pos < T.Len())
		{
			if (Cur.IsEmpty()) { while (Pos < T.Len() && T[Pos] == TEXT(' ')) Pos++; if (Pos >= T.Len()) break; }
			if (T[Pos] == TEXT('\n')) { Lines.Add(Cur.TrimEnd()); Cur.Reset(); Pos++; continue; }
			int32 End = Pos;
			if (T[End] == TEXT(' ')) { while (End < T.Len() && T[End] == TEXT(' ')) End++; }
			else if (IsWideBreak(T[End])) { End = Step(T, End); while (End < T.Len() && (T[End] == 0x3001 || T[End] == 0x3002 || T[End] == 0xFF0C || T[End] == 0xFF0E)) End++; }
			else { while (End < T.Len() && T[End] != TEXT(' ') && T[End] != TEXT('\n') && !IsWideBreak(T[End])) End = Step(T, End); }
			const FString Tok = T.Mid(Pos, FMath::Max(Step(T, Pos) - Pos, End - Pos));
			if (!Cur.IsEmpty() && !Tok.TrimStart().IsEmpty() && Wide(F, Px, (Cur + Tok).TrimEnd()) > MaxW) { Lines.Add(Cur.TrimEnd()); Cur.Reset(); continue; }
			if (Cur.IsEmpty() && Wide(F, Px, Tok) > MaxW)
			{
				int32 K = Step(Tok, 0);
				if (K < Tok.Len())
				{
					while (K < Tok.Len()) { const int32 Next = Step(Tok, K); if (Wide(F, Px, Tok.Left(Next)) > MaxW) break; K = Next; }
					Lines.Add(Tok.Left(K)); Pos += K; continue;
				}
			}
			Cur += Tok; Pos += Tok.Len();
		}
		if (!Cur.TrimEnd().IsEmpty()) Lines.Add(Cur.TrimEnd()); if (Lines.IsEmpty()) Lines.Add(FString()); return Lines;
	}
	void Right(int32 F, double Px, const FString& T, double X, double BaseY, const FColor& C, double Alpha = 1, bool bItalic = false) { Text(F, Px, T, X - Wide(F, Px, T), BaseY, C, Alpha, bItalic); }
	/** Wypukły wielokąt (zgodnie z ruchem wskazówek zegara) z krawędzią wygładzoną na pół piksela w obie strony. */
	void Poly(TConstArrayView<FVector2D> P, const FColor& C, double Feather = .5) const
	{
		const int32 N = P.Num(), At = V.Num(); if (N < 3 || !C.A) return; const FSlateRenderTransform& X = G.GetAccumulatedRenderTransform(); const double F = Feather / FMath::Max(Dpi, .01f); const FColor Z(C.R, C.G, C.B, 0);
		for (int32 K = 0; K < N; K++) { const FVector2D E0 = (P[K] - P[(K + N - 1) % N]).GetSafeNormal(), E1 = (P[(K + 1) % N] - P[K]).GetSafeNormal(), N0(E0.Y, -E0.X), N1(E1.Y, -E1.X); FVector2D M = N0 + N1; const double L = FVector2D::DotProduct(M, N0); M = L > .2 ? M / L : N0; for (int32 J = 0; J < 2; J++) { const FVector2D Q = P[K] + M * (J ? F : -FMath::Min(F, .5 / Dpi)); V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(X, FVector2f(Q.X, Q.Y), FVector2f(.5f, .5f), J ? Z : C)); } }
		for (int32 K = 1; K < N - 1; K++) I.Append({SlateIndex(At), SlateIndex(At + K * 2), SlateIndex(At + K * 2 + 2)}); for (int32 K = 0; K < N; K++) { const int32 Q = At + K * 2, W = At + (K + 1) % N * 2; I.Append({SlateIndex(Q), SlateIndex(Q + 1), SlateIndex(W + 1), SlateIndex(Q), SlateIndex(W + 1), SlateIndex(W)}); }
	}
	void Box(double X, double Y, double W, double H2, const FColor& C, double Skew = 0) const { if (W <= 0) return; const double K = Skew * H2 / 2; const FVector2D P[] = {{X + K, Y}, {X + W + K, Y}, {X + W - K, Y + H2}, {X - K, Y + H2}}; Poly(P, C); }
	void Flush() { if (I.Num()) FSlateDrawElement::MakeCustomVerts(Out, Layer++, Dot, V, I, nullptr, 0, 0); V.Reset(); I.Reset(); }
};
void SDriftHud::Construct(const FArguments&)
{
	SetVisibility(EVisibility::HitTestInvisible); SetCanTick(false); Fonts();
	Tex.Reset(UTexture2D::CreateTransient(Map, Map, PF_B8G8R8A8)); Tex->SRGB = true; Tex->Filter = TF_Bilinear; Tex->AddressX = Tex->AddressY = TA_Clamp; Tex->NeverStream = true; Tex->UpdateResource(); MapBrush.SetResourceObject(Tex.Get()); MapBrush.ImageSize = FVector2D(Map / 2, Map / 2); MapBrush.DrawAs = ESlateBrushDrawType::Image;
}
SDriftHud::~SDriftHud() { MapBrush.SetResourceObject(nullptr); }
void SDriftHud::Stroke(TArray<float>& Field, FVector2f P, FVector2f Q, float R) const
{
	const FVector2f E = Q - P; const float L = FMath::Max(E.SizeSquared(), 1e-6f); const int32 X0 = FMath::Max(0, int32(FMath::Min(P.X, Q.X) - R)), X1 = FMath::Min(Map - 1, int32(FMath::Max(P.X, Q.X) + R)), Y0 = FMath::Max(0, int32(FMath::Min(P.Y, Q.Y) - R)), Y1 = FMath::Min(Map - 1, int32(FMath::Max(P.Y, Q.Y) + R));
	for (int32 Y = Y0; Y <= Y1; Y++) for (int32 X = X0; X <= X1; X++) { const FVector2f C(X + .5f - P.X, Y + .5f - P.Y); const float T = FMath::Clamp((C.X * E.X + C.Y * E.Y) / L, 0.f, 1.f), U = C.X - E.X * T, W = C.Y - E.Y * T; float& F = Field[Y * Map + X]; F = FMath::Min(F, std::sqrt(U * U + W * W)); }
}
void SDriftHud::SetTrack(const drift::Track& T)
{
	Road = &T; StartS = T.startS; FinishS = FMath::Max(T.finishS, T.startS + 1); Trace(int32(StartS), T.def.endless ? int32(StartS) + 460 : int32(FinishS)); Reset();
}
/** Rzut odcinka trasy na mapę, dopasowany do jej wielkości. */
void SDriftHud::Trace(int32 From, int32 To)
{
	const drift::Track& T = *Road; First = From; const int32 Last = FMath::Min(T.Length() - 1, To); double B[4] = {1e9, -1e9, 1e9, -1e9}; const auto Pr = [&T](int32 I) { return FVector2D((T.x[I] - T.z[I]) * UE_INV_SQRT_2, (T.x[I] + T.z[I]) * UE_INV_SQRT_2); };
	for (int32 I = First; I <= Last; I += 5) { const FVector2D P = Pr(I); B[0] = FMath::Min(B[0], P.X); B[1] = FMath::Max(B[1], P.X); B[2] = FMath::Min(B[2], P.Y); B[3] = FMath::Max(B[3], P.Y); } const double K = FMath::Min((Map - 44) / FMath::Max(B[1] - B[0], 1e-3), (Map - 44) / FMath::Max(B[3] - B[2], 1e-3)), Ox = Map / 2 - (B[0] + B[1]) / 2 * K, Oy = Map / 2 - (B[2] + B[3]) / 2 * K;
	Line.Reset(); for (int32 I = First; I <= Last; I++) { const FVector2D P = Pr(I); Line.Add(FVector2f(P.X * K + Ox, P.Y * K + Oy)); } Far.Init(99, Map * Map); for (int32 I = 0; I + 4 < Line.Num(); I += 4) Stroke(Far, Line[I], Line[I + 4], 20); Done.Init(99, Map * Map); DoneTo = 0;
}
void SDriftHud::Reset() { Done.Init(99, Map * Map); DoneTo = 0; Shown = Seen = 0; Held = 0; HoldTill = 0; Mult = 1; Bonus.Reset(); Count.Reset(); Delta.Reset(); MapT = 0; DriftA = 0; }
void SDriftHud::PaintMap(double S)
{
	if (!Road || !Tex) return; S = Safe(S, StartS); if (Road->def.endless) Trace(FMath::Max(0, int32(S) - 160), FMath::Max(0, int32(S) - 160) + 460); if (!Line.Num()) return; const int32 To = FMath::Clamp(int32(S) - First, 0, Line.Num() - 1); if (To < DoneTo) { Done.Init(99, Map * Map); DoneTo = 0; } while (DoneTo + 4 <= To) { Stroke(Done, Line[DoneTo], Line[DoneTo + 4], 6); DoneTo += 4; }
	const FVector2f M = Line[To]; TArray<TPair<FVector2f, FColor>> Dots; for (const FHudState::FDot& Q : D.Dots) if (std::isfinite(Q.S)) if (const int32 I = int32(Q.S) - First; Line.IsValidIndex(I)) Dots.Add({Line[I], Q.C}); FColor* Px = new FColor[Map * Map]; const auto Cover = [](float Dist, float R) { return FMath::Clamp(R - Dist + .5f, 0.f, 1.f); };
	for (int32 I = 0; I < Map * Map; I++)
	{
		const float Dx = I % Map + .5f - M.X, Dy = I / Map + .5f - M.Y, R = std::sqrt(Dx * Dx + Dy * Dy), F = Far[I]; float Rd = 99; for (const auto& Q : Dots) Rd = FMath::Min(Rd, std::sqrt(FMath::Square(I % Map + .5f - Q.Key.X) + FMath::Square(I / Map + .5f - Q.Key.Y))); if (F > 19 && R > 25 && Rd > 19) { Px[I] = FColor(0, 0, 0, 0); continue; } float C[3] = {0, 0, 0}, Al = 0; const auto Over = [&](float Cr, float Cg, float Cb, float K) { C[0] = C[0] * (1 - K) + Cr * K; C[1] = C[1] * (1 - K) + Cg * K; C[2] = C[2] * (1 - K) + Cb * K; Al = Al * (1 - K) + K; };
		// drop-shadow(0 1px 5px rgba(0,0,0,.6)) wokół całego rysunku, potem linie w kolejności i grubości z drawMap
		const float Sh = FMath::Max(.32f * (1 - FMath::SmoothStep(3.f, 17.f, F)), .55f * (1 - FMath::SmoothStep(7.f, 24.f, R))); Over(0, 0, 0, Sh); Over(0, 0, 0, .5f * Cover(F, 7.5f)); Over(255, 255, 255, .88f * Cover(F, 3.5f)); Over(255, 90, 31, Cover(Done[I], 3.5f)); if (Rd < 19) for (const auto& Q : Dots) { const float L = std::sqrt(FMath::Square(I % Map + .5f - Q.Key.X) + FMath::Square(I / Map + .5f - Q.Key.Y)); Over(Q.Value.R, Q.Value.G, Q.Value.B, Cover(L, 9)); Over(255, 255, 255, Cover(FMath::Abs(L - 9), 1.5f)); } Over(255, 90, 31, Cover(R, 12)); Over(255, 255, 255, Cover(FMath::Abs(R - 12), 2));
		Px[I] = Al > .002f ? FColor(uint8(C[0] / Al + .5f), uint8(C[1] / Al + .5f), uint8(C[2] / Al + .5f), uint8(Al * 255 + .5f)) : FColor(0, 0, 0, 0);
	}
	static const FUpdateTextureRegion2D Region(0, 0, 0, 0, Map, Map); Tex->UpdateTextureRegions(0, 1, &Region, Map * 4, 4, reinterpret_cast<uint8*>(Px), [](uint8* Q, const FUpdateTextureRegion2D*) { delete[] reinterpret_cast<FColor*>(Q); });
}
void SDriftHud::Event(const FHudEvent& E)
{
	if (E.Kind == "bonus") { Bonus.Add({UDriftMenu::T(E.Text), TEXT("+") + Int(E.Value), Now}); while (Bonus.Num() > 3) Bonus.RemoveAt(0); } else if (E.Kind == "mult") { Mult = FMath::Clamp(FMath::RoundToInt32(Safe(E.Value, 1.)), 1, 99); PopAt = Now; }
	else if (E.Kind == "bank" || E.Kind == "fail") { bFail = E.Kind == "fail"; bBank = true; Points = bFail ? UDriftMenu::T(E.Text) : TEXT("+") + Int(E.Value); Under = UDriftMenu::T(bFail ? TEXT("COMBO STRACONE") : TEXT("ZALICZONE")); HoldTill = Now + 1.1; }
	else if (E.Kind == "count") { Count = UDriftMenu::T(E.Text); CountAt = Now; } else if (E.Kind == "toast") { Toast = UDriftMenu::T(E.Text); ToastTill = Now + 1.7; } else if (E.Kind == "delta") { if (std::isfinite(E.Value)) { bDeltaGood = E.Value < 0; Delta = (bDeltaGood ? FString(TEXT("\u2212")) : FString(TEXT("+"))) + FString::Printf(TEXT("%.2f"), FMath::Min(FMath::Abs(E.Value), 9999.99)); DeltaTill = Now + 3.5; } } else if (E.Kind == "reset") Reset();
}
void SDriftHud::Fonts() { bKana = UDriftMenu::bKana; for (int32 I = 0; I < 3; I++) Saira[I] = Font(TEXT("saira-condensed"), 600 + I * 100, bKana); for (int32 I = 0; I < 2; I++) Barlow[I] = Font(TEXT("barlow-condensed"), 500 + I * 100, bKana); }
void SDriftHud::Feed(const FHudState& S, float Dt)
{
	if (bKana != UDriftMenu::bKana) Fonts();
	if (bDemo) return; if (!std::isfinite(Dt) || Dt < 0.f) Dt = 0.f; Now += Dt; D = S;
	D.Score = Safe(D.Score); D.Speed = Safe(D.Speed); D.Rpm = Safe(D.Rpm); D.Throttle = Safe(D.Throttle); D.Brake = Safe(D.Brake); D.Chain = Safe(D.Chain); D.Angle = Safe(D.Angle); D.Gap = Safe(D.Gap); D.Time = Safe(D.Time); D.S = Safe(D.S, StartS); D.Record = Safe(D.Record); D.RecordTime = Safe(D.RecordTime); D.Flash = Safe(D.Flash); D.Dist = Safe(D.Dist);
	for (double& W : D.Wear) W = Safe(W); if (!std::isfinite(D.Black)) D.Black = 0.f; if (!std::isfinite(D.Loaded)) D.Loaded = 0.f;
	Shown = Safe(Shown, D.Score); Shown += (D.Score - Shown) * FMath::Min(1., Dt * 9.); if (FMath::Abs(D.Score - Shown) < 2) Shown = D.Score; if (D.bDrift) { bBank = bFail = false; Mult = FMath::Max(1, D.Mult); }
	// w klatkach dodanych przez DLSS zmieniająca się cyfra jest mieszanką starej i nowej, więc przy ich generowaniu szybkie liczby odświeżają się 15 razy na sekundę, a nie w każdej klatce
	if (FDriftQuality::Shown() < 2 || (Held -= Dt) <= 0 || D.bDrift != bHeld) { Held = 1. / 15; bHeld = D.bDrift; Seen = Shown; HeldTime = D.Time; HeldSpeed = D.Speed; if (D.bDrift) { Points = Int(D.Chain); Under = FString::Printf(TEXT("%d\u00B0"), FMath::RoundToInt32(Cl(-999., D.Angle, 999.))); } } D.Time = HeldTime; D.Speed = HeldSpeed;
	const auto Go = [Dt](float& V, bool On, float T) { V = std::isfinite(V) ? FMath::Clamp(V + (On ? Dt : -Dt) / T, 0.f, 1.f) : 0.f; }; Go(DriftA, D.bDrift || Now < HoldTill, .25f); Go(ToastA, Now < ToastTill, .2f); Go(WearA, D.bDamage, .3f); if (Now > DeltaTill) Delta.Reset(); Bonus.RemoveAll([this](const FBonus& B) { return Now - B.Born > 1.5; });
	if ((MapT -= Dt) <= 0) { MapT = .08; PaintMap(D.S); } Invalidate(EInvalidateWidgetReason::Paint);
}
void SDriftHud::Demo(const FString& Kind)
{
	bDemo = !Kind.IsEmpty(); Reset(); ToastA = WearA = 0; Now = 100; if (!bDemo) return; const bool R = Kind == TEXT("drift"); D = FHudState(); D.bLoading = Kind == TEXT("load"); D.Loaded = .64f; D.LoadText = TEXT("Światło nieba"); D.Track = TEXT("AKIYAMA PASS"); D.Blurb = TEXT("Serpentyny, bariery i złote światło. Najlepsze miejsce, by nauczyć się driftu."); Shown = Seen = 12450; D.Record = 48200; D.Time = 67.3425; D.S = 1836.8; D.Speed = R ? 87 : 0; D.Gear = R ? 3 : 1; D.Rpm = (R ? 20 : 3) / 22.; D.Throttle = R ? .8 : 0; D.Brake = R ? .35 : 0; D.Mult = 4; D.Gap = .6; D.bWrong = Kind == TEXT("wrong");
	DriftA = ToastA = WearA = R; Mult = D.Mult; Points = Int(3218); Under = TEXT("38\u00B0"); Toast = TEXT("PUNKT KONTROLNY 2"); if (R) { bDeltaGood = true; Delta = TEXT("\u22120.84"); Bonus = {{TEXT("NEAR MISS"), TEXT("+250"), Now - .5}, {TEXT("CLEAN TRANSITION"), TEXT("+350"), Now - .5}}; } if (Kind == TEXT("count")) { Count = TEXT("2"); CountAt = Now - .3; }
	const double W[] = {.6, 0, .3, 0, .1, .9, 0, 0, .5}; for (int32 I = 0; I < 9; I++) D.Wear[I] = W[I]; PaintMap(D.S); Invalidate(EInvalidateWidgetReason::Paint);
}
int32 SDriftHud::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
	double W = G.GetLocalSize().X, H = G.GetLocalSize().Y; if (!std::isfinite(W) || !std::isfinite(H) || W <= 0 || H <= 0) return Layer;
	// poniżej 640×360 (np. 480×270) układ liczy się w wirtualnej przestrzeni ≥640×360 i skaluje równomiernie, bez sztucznego minimum okna
	const double UiScale = (W < 640 || H < 360) ? Cl(.25, FMath::Min(W / 640., H / 360.), 1.) : 1.;
	const FGeometry G2 = UiScale < 1. ? G.MakeChild(FVector2f(W / UiScale, H / UiScale), FSlateLayoutTransform(float(UiScale))) : G;
	W /= UiScale; H /= UiScale;
	FPen P(*this, G2, Out, Layer + 1); const double Qw = W / 100, Qh = H / 100, Mx = Cl(14, 2.4 * Qw, 42), My = Cl(12, 3.2 * Qh, 34);
	if (bDemo) { P.Box(-2, -2, W + 4, H + 4, FColor(0x4a, 0x55, 0x60)); P.Flush(); }
	if (D.bLoading)
	{
		P.Box(-2, -2, W + 4, H + 4, Ink); const double Bot = H - 7 * Qh, L = 6 * Qw, Wd = W - 12 * Qw, LoadP = Cl(0., D.Loaded, 1.); const double PtH = FMath::Max(FPen::Normal(B500, 17), FPen::Normal(S700, 17)); // od dołu: pasek 4 px z odstępem 7, wiersz z opisem, akapit, nazwa trasy
		P.Box(L, Bot - 4, Wd, 4, A(White, .24)); P.Box(L, Bot - 4, Wd * LoadP, 4, Orange); P.Flush(); const double Pt = Bot - 11 - PtH; P.Text(B500, 17, UDriftMenu::T(D.LoadText), L, Pt + FPen::Base(B500, 17, FPen::Normal(B500, 17)), White, 1, false, false); { const FString T = FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(LoadP * 100)); P.Text(S700, 17, T, L + Wd - P.Wide(S700, 17, T), Pt + FPen::Base(S700, 17, FPen::Normal(S700, 17)), White, 1, false, false); }
		const double Ph = FPen::Normal(B500, 22); const TArray<FString> Lines = P.Wrap(B500, 22, UDriftMenu::T(D.Blurb), FMath::Min(Wd, 34. * 22.)); const double Ptop = Pt - 5 - 30 - Ph * Lines.Num(), Fs = Cl(44, 11 * Qh, 120), Hh = Fs * .9;
		for (int32 I = 0; I < Lines.Num(); I++) P.Text(B500, 22, Lines[I], L, Ptop + I * Ph + FPen::Base(B500, 22, Ph), Mute, 1, false, false);
		P.Text(S800, Fs, D.Track, L, Ptop - 12 - Hh + FPen::Base(S800, Fs, Hh), White, 1, true, false); return P.Layer + 1;
	}
	if (Safe(D.Flash) > .001) { P.Box(-2, -2, W + 4, H + 4, A(White, D.Flash)); P.Flush(); }
	if (Safe(D.Black) > .001) { P.Box(-2, -2, W + 4, H + 4, A(FColor::Black, D.Black)); P.Flush(); }
	// ── lewy górny róg: wynik, rekord, czas ──
	double LeftBot = My, LeftRight = Mx, MapLeft = W - Mx, BrLeft = W - Mx;
	{ const bool bPos = !D.Pos.IsEmpty(); const double Fs = bPos ? 28 : Cl(36, 6.2 * Qh, 60); double Y = My; if (bPos) { const double Ps = Cl(46, 8 * Qh, 84); P.Text(S800, Ps, D.Pos, Mx, Y + FPen::Base(S800, Ps, Ps * .9), White, 1, true); LeftRight = FMath::Max(LeftRight, Mx + P.Wide(S800, Ps, D.Pos)); Y += Ps * .9; } const FString Sc = Int(Seen); P.Text(S700, Fs, Sc, Mx, Y + FPen::Base(S700, Fs, Fs * .95), White, bPos ? .85 : 1); LeftRight = FMath::Max(LeftRight, Mx + P.Wide(S700, Fs, Sc)); Y += Fs * .95; const double Hb = FPen::Normal(S600, 22), Bl = FPen::Base(S600, 22, Hb);
	for (int32 I = 0; I < 2; I++) { Y += 5; const FString L = UDriftMenu::T(I ? TEXT("Czas") : TEXT("Rekord")), T = I ? Safe(D.Time) > 0 ? Clock(D.Time) : TEXT("00:00.000") : D.bTimed ? Clock(D.RecordTime) : Int(D.Record); P.Text(B500, 18, L, Mx, Y + Bl, Soft); const double X = Mx + P.Wide(B500, 18, L) + 10; P.Text(S600, 22, T, X, Y + Bl, White); LeftRight = FMath::Max(LeftRight, X + P.Wide(S600, 22, T)); if (I && !Delta.IsEmpty()) { const double Tw = FMath::Max(P.Wide(S600, 22, T), P.Wide(S600, 22, TEXT("88:88.888"))); P.Text(S600, 22, Delta, X + Tw + 10, Y + Bl, bDeltaGood ? FColor(0x59, 0xe0, 0x8a) : FColor(0xff, 0x6a, 0x5c)); LeftRight = FMath::Max(LeftRight, X + Tw + 10 + P.Wide(S600, 22, Delta)); } Y += Hb; } LeftBot = Y; }
	// ── prawy górny róg: mapa i postęp ──
	{ const double Wd = Cl(120, 21 * Qh, 196), X = W - Mx - Wd; MapLeft = X; double Y = My; FSlateDrawElement::MakeBox(Out, P.Layer++, G2.ToPaintGeometry(FVector2f(Wd, Wd), FSlateLayoutTransform(FVector2f(X, Y))), &MapBrush, ESlateDrawEffect::None, FLinearColor::White); Y += Wd + 7; const double Q = Cl(0., (Safe(D.S) - StartS) / FMath::Max(FinishS - StartS, 1e-6), 1.); if (!D.bEndless) { P.Box(X - 1, Y - 1, Wd + 2, 5, A(FColor::Black, .44)); P.Box(X, Y, Wd, 3, A(White, .28)); P.Box(X, Y, Wd * Q, 3, Orange); P.Flush(); Y += 8; }
	const FString Lab = UDriftMenu::T(D.bEndless ? TEXT("Dystans") : TEXT("Postęp")), Val = D.bEndless ? Int(D.Dist) + TEXT(" m") : FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Q * 100));
	// w niskich oknach (mapa 120 px) długie tłumaczenie i 5+ cyfr zmniejszają pismo, żeby zachować odstęp ≥ 8 px (a w skrajnym przypadku przechodzą w drugi wiersz)
	double Mf = 17.; const double PairW = P.Wide(B500, Mf, Lab) + P.Wide(S700, Mf, Val);
	if (PairW + 8 > Wd) Mf = Cl(10., Mf * FMath::Max(1., Wd - 8) / FMath::Max(1., PairW), 17.);
	const double Lw = P.Wide(B500, Mf, Lab), Vw = P.Wide(S700, Mf, Val), Lh = FPen::Normal(B500, Mf), Vh = FPen::Normal(S700, Mf);
	if (Lw + Vw + 6 <= Wd) { P.Text(B500, Mf, Lab, X, Y + FPen::Base(B500, Mf, Lh), White); P.Right(S700, Mf, Val, X + Wd, Y + FPen::Base(S700, Mf, Vh), White); }
	else { P.Text(B500, Mf, Lab, X, Y + FPen::Base(B500, Mf, Lh), White); P.Right(S700, Mf, Val, X + Wd, Y + Lh + FPen::Base(S700, Mf, Vh), White); } }
	// ── prawy dolny róg: prędkość, bieg, obroty, pedały, stan auta ──
	{ const double Wd = Cl(190, 31 * Qh, 270), X = W - Mx - Wd, Bot = H - My, Ph = FPen::Normal(B500, 15), Ped = Ph * 2 + 4; BrLeft = X; double Y = Bot - Ped; const FString Nm[2] = {UDriftMenu::T(TEXT("Gaz")), UDriftMenu::T(TEXT("Hamulec"))}; const double Lb = FMath::Max(P.Wide(B500, 15, Nm[0]), P.Wide(B500, 15, Nm[1])) + 9; const double Bar[2] = {D.Throttle, D.Brake};
	for (int32 I = 0; I < 2; I++) { const double Yy = Y + I * (Ph + 4); P.Text(B500, 15, Nm[I], X, Yy + FPen::Base(B500, 15, Ph), Soft); P.Box(X + Lb - 1, Yy + (Ph - 4) / 2 - 1, Wd - Lb + 2, 6, A(FColor::Black, .45)); P.Box(X + Lb, Yy + (Ph - 4) / 2, Wd - Lb, 4, A(White, .24)); P.Box(X + Lb, Yy + (Ph - 4) / 2, (Wd - Lb) * Cl(0., Bar[I], 1.), 4, I ? Red : White); } P.Flush(); Y -= 9 + 13;
	const int32 N = FMath::RoundToInt32(Cl(0., D.Rpm, 1.) * 22); const double Cw = (Wd - 63) / 22, RpmSkew = std::tan(16 * PI / 180); for (int32 I = 0; I < 22; I++) P.Box(X + I * (Cw + 3) - 1, Y - 1, Cw + 2, 15, A(FColor::Black, .42), RpmSkew); for (int32 I = 0; I < 22; I++) P.Box(X + I * (Cw + 3), Y, Cw, 13, I < N ? (I > 17 ? Orange : White) : A(White, .24), RpmSkew); P.Flush(); Y -= 14;
	const double Vs = Cl(62, 11.5 * Qh, 108), Gs = Cl(28, 5 * Qh, 46); const FString V = FString::FromInt(FMath::RoundToInt32(Cl(-999., D.Speed, 9999.))), Gr = D.Gear < 0 ? FString(TEXT("R")) : FString::FromInt(D.Gear); const double Uw = P.Wide(B500, 17, TEXT("km/h")), Gw = FMath::Max3(Uw, P.Wide(S700, Gs, Gr), Gs * .7), Uy = Y - 3 - 17; P.Text(B500, 17, TEXT("km/h"), X + Wd - Gw, Uy + FPen::Base(B500, 17, 17), Soft); P.Right(S700, Gs, Gr, X + Wd, Uy - Gs * .8 + FPen::Base(S700, Gs, Gs * .8), Orange);
	P.Text(S800, Vs, V, X + Wd - Gw - 12 - P.Wide(S800, Vs, V), Y - Vs * .8 + FPen::Base(S800, Vs, Vs * .8), White, 1, true);
	if (WearA > .003f)
	{
		const double Hd = Cl(58, 11 * Qh, 96), K = Hd / 84, Dx = X - 16 - 44 * K, Dy = Bot - Hd, Al = Ease(WearA); BrLeft = FMath::Min(BrLeft, Dx); const auto At = [&](double A0, double B0) { return FVector2D(Dx + A0 * K, Dy + B0 * K); };
		const auto Cap = [&](double Y0, double Y1, double Ye) { TArray<FVector2D> L; const auto Quad = [&](FVector2D Q0, FVector2D Q1, FVector2D Q2) { for (int32 I = 0; I <= 10; I++) { const double T = I / 10.; const FVector2D Z = Q0 * (1 - T) * (1 - T) + Q1 * 2 * T * (1 - T) + Q2 * T * T; if (!L.Num() || !L.Last().Equals(At(Z.X, Z.Y), .01)) L.Add(At(Z.X, Z.Y)); } }; Quad({10, Y0}, {10, Y1}, {22, Ye}); Quad({22, Ye}, {34, Y1}, {34, Y0}); if (Ye > Y0) Algo::Reverse(L); return L; };
		const auto Rect = [&](double A0, double B0, double A1, double B1) { return TArray<FVector2D>{At(A0, B0), At(A1, B0), At(A1, B1), At(A0, B1)}; }; const auto Round = [&](double Rx, double Ry) { TArray<FVector2D> L; const double C[4][3] = {{Rx + 2, Ry + 2, 180}, {Rx + 4, Ry + 2, 270}, {Rx + 4, Ry + 12, 0}, {Rx + 2, Ry + 12, 90}}; for (const auto& Q : C) for (int32 I = 0; I <= 4; I++) { const double An = (Q[2] + I * 22.5) * PI / 180; L.Add(At(Q[0] + 2 * std::cos(An), Q[1] + 2 * std::sin(An))); } return L; };
		const TArray<FVector2D> S[9] = {Cap(20, 3, 3), Cap(64, 81, 81), Rect(9, 23, 17, 61), Rect(27, 23, 35, 61), Rect(19.5, 23, 24.5, 61), Round(2, 12), Round(36, 12), Round(2, 58), Round(36, 58)};
		for (int32 I = 0; I < 9; I++) { TArray<FVector2D> Q = S[I]; for (FVector2D& Z : Q) Z.Y += 1; P.Poly(Q, A(FColor::Black, .48 * Al * (Cl(0., D.Wear[I] * 1.25, 1.) >= .025 ? 1 : .55)), 3); } P.Flush();
		for (int32 I = 0; I < 9; I++) { const double T = FMath::RoundToInt32(Cl(0., D.Wear[I] * 1.25, 1.) * 20) / 20.; FColor C = A(White, .34); if (T >= .03) { const double Hu = FMath::RoundToDouble(48 - 48 * T), Li = FMath::RoundToDouble(62 - 8 * T) / 100, Ch = (1 - FMath::Abs(2 * Li - 1)) * .95, X2 = Ch * (1 - FMath::Abs(std::fmod(Hu / 60, 2.) - 1)), M = Li - Ch / 2; C = FColor(uint8((Ch + M) * 255 + .5), uint8((X2 + M) * 255 + .5), uint8(M * 255 + .5)); } P.Poly(S[I], A(C, Al)); } P.Flush();
	} }
	// ── góra, środek: trwający drift ──
	if (DriftA > .003f)
	{
		const double Al = Ease(DriftA); double Fs = Cl(40, 7.4 * Qh, 72), Ms = Cl(25, 4.3 * Qh, 40), As = Cl(22, 3.6 * Qh, 32), Cx = W / 2, BarW = 210; double Y = Cl(10, 3 * Qh, 32);
		const FString Mt = FString::Printf(TEXT("x%d"), Mult);
		double PtsW = 0, Mtw = 0, Mw = 0, Mh = 0, Aw = 0, Ah = 0, Lh = 0;
		const auto Measure = [&]() { PtsW = P.Wide(S800, Fs, Points); Mtw = P.Wide(S800, Ms, Mt); Mw = FMath::Max(Mtw, P.Wide(S800, Ms, TEXT("x8"))) + 26; Mh = Ms + 7; Aw = bBank ? P.Wide(S700, As, Under) : FMath::Max(P.Wide(S700, As, Under), P.Wide(S700, As, TEXT("88\u00B0"))); Ah = FPen::Normal(S700, As); Lh = FMath::Max(Mh, Ah); };
		Measure();
		// w wąskich oknach (np. 640×360) środkowy blok nie wchodzi na lewy blok ani mapę
		const double DriftMin = LeftRight + 10, DriftMax = MapLeft - 10, DriftAvail = DriftMax - DriftMin;
		if (DriftAvail > 60)
		{
			BarW = FMath::Min(BarW, DriftAvail - 2);
			double Half = FMath::Max3(PtsW, Mw + 26 + Aw, BarW + 2) / 2;
			if (2 * Half > DriftAvail) { const double Fit = Cl(.55, DriftAvail / (2 * Half), 1.); Fs *= Fit; Ms *= Fit; As *= Fit; Measure(); Half = FMath::Max3(PtsW, Mw + 26 + Aw, BarW + 2) / 2; }
			if (Cx - Half < DriftMin) Cx = FMath::Min(DriftMax - Half, DriftMin + Half);
			else if (Cx + Half > DriftMax) Cx = FMath::Max(DriftMin + Half, DriftMax - Half);
		}
		P.Text(S800, Fs, Points, Cx - PtsW / 2, Y + FPen::Base(S800, Fs, Fs * .92), bFail ? Bad : White, Al, true); Y += Fs * .92 + 5;
		const double X = Cx - (Mw + 26 + Aw) / 2, My0 = Y + (Lh - Mh) / 2, Pop = Now - PopAt < .28 ? 1.55 - .55 * Ease((Now - PopAt) / .28) : 1; const FVector2D C(X + Mw / 2, My0 + Mh / 2); const double Tn = std::tan(9 * PI / 180);
		P.Box(C.X - Mw / 2 * Pop, C.Y - Mh / 2 * Pop, Mw * Pop, Mh * Pop, A(Orange, Al), Tn); P.Flush(); const double Bl = My0 + 3 + FPen::Base(S800, Ms, Ms); P.Text(S800, Ms, Mt, X + (Mw - Mtw) / 2 + (C.Y - Bl) * Tn, Bl, Ink, Al, true, false, Pop, C, FPen::Slant + Tn);
		P.Text(S700, As, Under, X + Mw + 26, Y + (Lh - Ah) / 2 + FPen::Base(S700, As, Ah), White, Al); Y += Lh + 10; const double Gp = BarW * (bBank ? 0 : Cl(0., D.Gap, 1.)); P.Box(Cx - BarW / 2 - 1, Y - 1, BarW + 2, 5, A(FColor::Black, .45 * Al)); P.Box(Cx - BarW / 2, Y, BarW, 3, A(White, .24 * Al)); P.Box(Cx - Gp / 2, Y, Gp, 3, A(White, Al)); P.Flush();
	}
	// ── premie: dojazd z dołu, na końcu odpływają do góry ──
	{ const double Fs = Cl(23, 3.9 * Qh, 36), X = Cl(20, 2.2 * Qw, 44); double Y = FMath::Max((D.bCab ? 37.5 : 24) * Qh, LeftBot + 26); for (const FBonus& B : Bonus) { const double T = (Now - B.Born) / 1.5, In = Ease(T / .09), Off = Ease((T - .72) / .28), Al = T < .09 ? In : 1 - Off, Dy = T < .09 ? 12 * (1 - In) : -14 * Off, Sc = T < .09 ? 1.18 - .18 * In : 1; const double Bw = P.Wide(S800, Fs, B.Text), Tw = Bw + 12 + P.Wide(S800, Fs, B.Points); const FVector2D C(X + Tw / 2, Y + Dy + Fs / 2); P.Text(S800, Fs, B.Text, X, Y + Dy + FPen::Base(S800, Fs, Fs), White, Al, true, true, Sc, C); P.Text(S800, Fs, B.Points, X + Bw + 12, Y + Dy + FPen::Base(S800, Fs, Fs), Orange, Al, true, true, Sc, C); Y += Fs + 3; } }
	// ── odliczanie, zły kierunek, komunikat ──
	if (const double T = (Now - CountAt) / .8; T < 1 && !Count.IsEmpty()) { const double Fs = Cl(90, 21 * Qh, 200), In = Ease(T / .18), Off = Ease((T - .7) / .3), Al = T < .18 ? In : 1 - Off, Sc = T < .18 ? 1.7 - .7 * In : 1 - .1 * Off; const FVector2D C(W / 2, H * .38); P.Text(S800, Fs, Count, W / 2 - P.Wide(S800, Fs, Count) / 2, H * .38 - Fs / 2 + FPen::Base(S800, Fs, Fs), White, Al, true, true, Sc, C); }
	if (D.bWrong) { const FString T = UDriftMenu::T(TEXT("ZŁY KIERUNEK")); const double Tw = P.Wide(S800, 32, T), Th = FPen::Normal(S800, 32), Bw = Tw + 56, Bh = Th + 18, X = W / 2 - Bw / 2, Y = H * .4 - Bh / 2; P.Box(X, Y, Bw, Bh, FColor(0xd4, 0x2a, 0x1e)); P.Flush(); P.Text(S800, 32, T, X + 28, Y + 9 + FPen::Base(S800, 32, Th), White, 1, false, false); }
	if (ToastA > .003f)
	{
		const double Al = Ease(ToastA); double Tpx = 20, Tw = P.Wide(B600, Tpx, Toast), Th = FPen::Normal(B600, Tpx), Bw = Tw + 47, Bh = Th + 18, X = W / 2 - Bw / 2, Y = H - Cl(24, 9 * Qh, 90) - Bh;
		// w małych i 4:3 oknach komunikat odsuwa się w lewo od ikony uszkodzeń/prędkościomierza i w razie potrzeby zmniejsza lub zawija
		const double LimR = FMath::Min(W - Mx, BrLeft - 12), MaxW = LimR - Mx;
		if ((X + Bw > LimR || X < Mx) && MaxW > 80)
		{
			if (Bw > MaxW) { Tpx = Cl(12., Tpx * FMath::Max(1., MaxW - 47) / FMath::Max(1., Tw), 20.); Tw = P.Wide(B600, Tpx, Toast); Th = FPen::Normal(B600, Tpx); Bw = Tw + 47; Bh = Th + 18; Y = H - Cl(24, 9 * Qh, 90) - Bh; }
			X = FMath::Max(Mx, FMath::Min(X, LimR - Bw));
		}
		const TArray<FString> TLines = Bw > MaxW && MaxW > 80 ? P.Wrap(B600, Tpx, Toast, FMath::Max(Tpx + 1, MaxW - 47)) : TArray<FString>{Toast};
		if (TLines.Num() > 1) { double Mw = 0; for (const FString& L : TLines) Mw = FMath::Max(Mw, P.Wide(B600, Tpx, L)); Bw = FMath::Min(MaxW, Mw + 47); Bh = Th * TLines.Num() + 18; X = FMath::Max(Mx, FMath::Min(W / 2 - Bw / 2, LimR - Bw)); Y = FMath::Max(My, H - Cl(24, 9 * Qh, 90) - Bh); }
		P.Box(X, Y, Bw, Bh, A(FColor(14, 15, 18), .80 * Al)); P.Box(X, Y, 3, Bh, A(Orange, Al)); P.Flush();
		for (int32 I = 0; I < TLines.Num(); I++) P.Text(B600, Tpx, TLines[I], X + 25, Y + 9 + I * Th + FPen::Base(B600, Tpx, Th), White, Al, false, false);
	}
	if (!D.Fps.IsEmpty()) P.Text(S600, 15, D.Fps, (W - P.Wide(S600, 15, D.Fps)) / 2, H - 8 - FPen::Normal(S600, 15) + FPen::Base(S600, 15, FPen::Normal(S600, 15)), White);
	return P.Layer + 1;
}
