#include "UI/DBUiKit.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalRenderResources.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// ---------------------------------------------------------------- Files

UTexture2D* DBUi::Load(const TCHAR* File, bool bSmoothZoom)
{
	const FString Path = FPaths::ProjectDir() / TEXT("SourceAssets/UI") / File;
	FImage Image;
	if (!FImageUtils::LoadImage(*Path, Image))
	{
		UE_LOG(LogTemp, Warning, TEXT("Interface picture missing: %s"), *Path);
		return nullptr;
	}
	Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	int32 Wide = Image.SizeX, High = Image.SizeY;
	TArray64<uint8> Pixels = MoveTemp(Image.RawData);
	UTexture2D* Result = UTexture2D::CreateTransient(Wide, High, PF_B8G8R8A8, NAME_None, Pixels);
	if (!Result) return nullptr;
	// Smaller copies stop thin lines and lettering from shimmering when drawn small.
	// Colour is weighted by coverage so clear pixels cannot darken an edge.
	while (Wide > 8 && High > 8)
	{
		const int32 W2 = Wide / 2, H2 = High / 2;
		TArray64<uint8> Half;
		Half.SetNumUninitialized(int64(W2) * H2 * 4);
		for (int32 Y = 0; Y < H2; ++Y)
		{
			const uint8* A = Pixels.GetData() + int64(Y) * 2 * Wide * 4;
			const uint8* B = A + int64(Wide) * 4;
			uint8* Out = Half.GetData() + int64(Y) * W2 * 4;
			for (int32 X = 0; X < W2; ++X, A += 8, B += 8, Out += 4)
			{
				const uint32 Cover = A[3] + A[7] + B[3] + B[7];
				for (int32 C = 0; C < 3; ++C)
					Out[C] = Cover == 1020 ? uint8((A[C] + A[C + 4] + B[C] + B[C + 4] + 2) / 4)
						: Cover ? uint8((A[C] * A[3] + A[C + 4] * A[7] + B[C] * B[3] + B[C + 4] * B[7] + Cover / 2) / Cover)
						: uint8((A[C] + A[C + 4] + B[C] + B[C + 4] + 2) / 4);
				Out[3] = uint8((Cover + 2) / 4);
			}
		}
		FTexture2DMipMap* Mip = new FTexture2DMipMap();
		Mip->SizeX = W2;
		Mip->SizeY = H2;
		Mip->SizeZ = 1;
		Mip->BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Mip->BulkData.Realloc(Half.Num()), Half.GetData(), Half.Num());
		Mip->BulkData.Unlock();
		Result->GetPlatformData()->Mips.Add(Mip);
		Pixels = MoveTemp(Half);
		Wide = W2;
		High = H2;
	}
	Result->NeverStream = true;
	Result->SRGB = true;
	Result->AddressX = Result->AddressY = TA_Clamp;
	Result->Filter = bSmoothZoom ? TF_Trilinear : TF_Bilinear;
	Result->UpdateResource();
	return Result;
}

FString DBUi::Grouped(int32 Value)
{
	FString Digits = FString::FromInt(FMath::Abs(Value));
	for (int32 I = Digits.Len() - 3; I > 0; I -= 3) Digits.InsertAt(I, TEXT(","));
	return Value < 0 ? TEXT("-") + Digits : Digits;
}

// ---------------------------------------------------------------- Lettering

bool FDBLetters::Load(const FString& File)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() < 10) return false;
	int32 At = 4;
	auto Next = [&]() { const int16 V = int16(Bytes[At] | Bytes[At + 1] << 8); At += 2; return V; };
	Faces = Next();
	const int32 SizeCount = Next();
	Count = Next();
	if (Bytes.Num() != 10 + 2 * SizeCount + 2 * Count + 14 * Faces * SizeCount * Count + Faces * Count * Count) { Count = 0; return false; }
	for (int32 I = 0; I < SizeCount; ++I) Sizes.Add(Next());
	for (int16& Slot : Lookup) Slot = -1;
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 Letter = uint16(Next());
		if (Letter < 128) Lookup[Letter] = int16(I);
		else Extra.Add(TCHAR(Letter), I);
	}
	Glyphs.SetNumUninitialized(Faces * SizeCount * Count);
	for (FGlyph& G : Glyphs)
	{
		G.X = Next(); G.Y = Next(); G.W = Next(); G.H = Next();
		G.Left = Next(); G.Top = Next(); G.Advance = Next();
	}
	Kerning.SetNumUninitialized(Faces * Count * Count);
	FMemory::Memcpy(Kerning.GetData(), Bytes.GetData() + At, Kerning.Num());
	return true;
}

int32 FDBLetters::Find(TCHAR Letter) const
{
	const int32 Code = int32(Letter);
	if (Code >= 0 && Code < 128) return Lookup[Code] >= 0 ? Lookup[Code] : Lookup[int32('?')];
	const int32* Found = Extra.Find(Letter);
	return Found ? *Found : Lookup[int32('?')];
}

int32 FDBLetters::Nearest(float Pixels, float& Scale) const
{
	int32 Best = 0;
	for (int32 I = 1; I < Sizes.Num(); ++I)
		if (FMath::Abs(Sizes[I] - Pixels) < FMath::Abs(Sizes[Best] - Pixels)) Best = I;
	Scale = Pixels / Sizes[Best];
	// Whole letters stay pixel sharp. A few percent of size is not visible.
	if (FMath::Abs(Scale - 1.f) < .055f) Scale = 1.f;
	else if (Scale > 1.f && Best + 1 < Sizes.Num()) Scale = Pixels / Sizes[++Best];
	return Best;
}

float FDBUi::Run(const FString& Words, float X, float Y, float Size, const FLinearColor* Tint, bool bBold) const
{
	if (!Letters || !Letters->Count) return 0.f;
	float Scale = 1.f;
	const int32 Face = bBold ? 1 : 0, Row = Letters->Nearest(Size * Unit, Scale);
	const bool bSharp = Scale == 1.f;
	const float Em = Letters->Sizes[Row];
	float Pen = 0.f;
	int32 Last = -1;
	for (const TCHAR Letter : Words.GetCharArray())
	{
		if (!Letter) break;
		const int32 I = Letters->Find(Letter);
		const auto& G = Letters->Glyph(Face, Row, I);
		if (Last >= 0) Pen += Letters->Kern(Face, Last, I) * Em / 256.f;
		if (Tint && G.W > 0)
		{
			float PX = X + (Pen + G.Left) * Scale, PY = Y + G.Top * Scale;
			if (bSharp) PX = FMath::RoundToFloat(X + Pen) + G.Left;
			const float A = PX + G.W * Scale, B = PY + G.H * Scale;
			const FVector2D At[4] = { { PX, PY }, { A, PY }, { A, B }, { PX, B } };
			const float U0 = G.X / DBArt::LetterW, V0 = G.Y / DBArt::LetterH;
			const float U1 = (G.X + G.W) / DBArt::LetterW, V1 = (G.Y + G.H) / DBArt::LetterH;
			const FVector2D UV[4] = { { U0, V0 }, { U1, V0 }, { U1, V1 }, { U0, V1 } };
			const FLinearColor All[4] = { *Tint, *Tint, *Tint, *Tint };
			const_cast<FDBUi*>(this)->Quad(Lettering, At, UV, All);
		}
		Pen += G.Advance / 64.f;
		Last = I;
	}
	return Pen * Scale;
}

void FDBUi::Put(const FString& Words, float X, float Y, float Size, const FLinearColor& Tint, bool bBold)
{
	Run(Words, X, FMath::RoundToFloat(Y + .35f * Size * Unit), Size, &Tint, bBold);
}

float FDBUi::Wide(const FString& Words, float Size, bool bBold) const { return Run(Words, 0.f, 0.f, Size, nullptr, bBold) / Unit; }

float FDBUi::Text(const FString& Words, float X, float Y, float Size, const FLinearColor& Tint, EDBAlign Align, bool bBold, float Shadow)
{
	const float Long = Wide(Words, Size, bBold);
	if (Align == EDBAlign::Centre) X -= Long * .5f;
	else if (Align == EDBAlign::Right) X -= Long;
	const float PX = FMath::RoundToFloat(X * Unit), PY = Y * Unit, Drop = FMath::Max(1.f, FMath::RoundToFloat(Size * Unit * .055f));
	if (Shadow > 0.f) Put(Words, PX + Drop, PY + Drop, Size, FLinearColor(0.f, 0.f, 0.f, Shadow * Tint.A), bBold);
	Put(Words, PX, PY, Size, Tint, bBold);
	return Long;
}

float FDBUi::Lines(const FString& Words, float X, float Y, float Width, float Size, const FLinearColor& Tint, bool bDraw, EDBAlign Align)
{
	TArray<FString> Parts;
	Words.ParseIntoArray(Parts, TEXT(" "));
	FString Row;
	float Used = 0.f;
	auto Finish = [&]()
	{
		if (bDraw) Text(Row, X, Y + Used, Size, Tint, Align);
		Used += Size * 1.32f;
		Row.Reset();
	};
	for (const FString& Part : Parts)
	{
		const FString Longer = Row.IsEmpty() ? Part : Row + TEXT(" ") + Part;
		if (!Row.IsEmpty() && Wide(Longer, Size) > Width) { Finish(); Row = Part; }
		else Row = Longer;
	}
	if (!Row.IsEmpty()) Finish();
	return Used;
}

// ---------------------------------------------------------------- Shapes

void FDBUi::Begin(UCanvas* InCanvas, float InUnit)
{
	Canvas = InCanvas;
	Unit = InUnit;
	W = Canvas->ClipX / Unit;
	H = Canvas->ClipY / Unit;
	Alpha = 1.f;
	Bound = nullptr;
	Waiting.Reset();
}

void FDBUi::Flush()
{
	if (Waiting.Num() && Canvas)
	{
		const FTexture* Resource = Bound ? static_cast<const FTexture*>(Bound->GetResource()) : nullptr;
		FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, Resource ? Resource : GWhiteTexture);
		Item.TriangleList = MoveTemp(Waiting);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	Waiting.Reset();
}

bool FDBUi::Over(float X, float Y, float Wide_, float High) const
{
	return Mouse.X >= X && Mouse.X < X + Wide_ && Mouse.Y >= Y && Mouse.Y < Y + High;
}

void FDBUi::Tri(UTexture2D* From, const FVector2D* At, const FVector2D* UV, const FLinearColor* Tint)
{
	if (!From) return;
	if (From != Bound) { Flush(); Bound = From; }
	FCanvasUVTri& T = Waiting.AddDefaulted_GetRef();
	T.V0_Pos = At[0]; T.V1_Pos = At[1]; T.V2_Pos = At[2];
	T.V0_UV = UV[0]; T.V1_UV = UV[1]; T.V2_UV = UV[2];
	T.V0_Color = DBUi::Fade(Tint[0], Alpha);
	T.V1_Color = DBUi::Fade(Tint[1], Alpha);
	T.V2_Color = DBUi::Fade(Tint[2], Alpha);
}

void FDBUi::Quad(UTexture2D* From, const FVector2D* At, const FVector2D* UV, const FLinearColor* Tint)
{
	Tri(From, At, UV, Tint);
	const FVector2D P[3] = { At[0], At[2], At[3] }, T[3] = { UV[0], UV[2], UV[3] };
	const FLinearColor C[3] = { Tint[0], Tint[2], Tint[3] };
	Tri(From, P, T, C);
}

void FDBUi::Picture(UTexture2D* From, float X, float Y, float Wide_, float High, float SX, float SY, float SW, float SH, const FLinearColor& Tint)
{
	if (!From) return;
	const float A = X * Unit, B = Y * Unit, C = (X + Wide_) * Unit, D = (Y + High) * Unit;
	const float TW = From->GetSizeX(), TH = From->GetSizeY();
	const FVector2D At[4] = { { A, B }, { C, B }, { C, D }, { A, D } };
	const FVector2D UV[4] = { { SX / TW, SY / TH }, { (SX + SW) / TW, SY / TH }, { (SX + SW) / TW, (SY + SH) / TH }, { SX / TW, (SY + SH) / TH } };
	const FLinearColor All[4] = { Tint, Tint, Tint, Tint };
	Quad(From, At, UV, All);
}

void FDBUi::Piece(const FDBPiece& P, float X, float Y, float Wide_, float High, const FLinearColor& Tint)
{
	Picture(Sheet, X, Y, Wide_, High, P.X, P.Y, P.W, P.H, Tint);
}

void FDBUi::Mirror(const FDBPiece& P, float X, float Y, float Wide_, float High, bool bAcross, bool bDown, const FLinearColor& Tint)
{
	Picture(Sheet, X, Y, Wide_, High, bAcross ? P.X + P.W : P.X, bDown ? P.Y + P.H : P.Y, bAcross ? -P.W : P.W, bDown ? -P.H : P.H, Tint);
}

void FDBUi::Turned(const FDBPiece& P, float X, float Y, float Size, const FVector2D& Up, const FLinearColor& Tint)
{
	const FVector2D Middle_(X * Unit, Y * Unit), Down = Up * (-.5 * Size * Unit), Right(Down.Y, -Down.X);
	const FVector2D At[4] = { Middle_ - Right - Down, Middle_ + Right - Down, Middle_ + Right + Down, Middle_ - Right + Down };
	const float U0 = P.X / DBArt::SheetW, V0 = P.Y / DBArt::SheetH, U1 = (P.X + P.W) / DBArt::SheetW, V1 = (P.Y + P.H) / DBArt::SheetH;
	const FVector2D UV[4] = { { U0, V0 }, { U1, V0 }, { U1, V1 }, { U0, V1 } };
	const FLinearColor All[4] = { Tint, Tint, Tint, Tint };
	Quad(Sheet, At, UV, All);
}

void FDBUi::Slice(const FDBPiece& P, float Corner, float Scale, float X, float Y, float Wide_, float High, const FLinearColor& Tint)
{
	const float Edge = FMath::Min(Corner * Scale, FMath::Min(Wide_, High) * .5f);
	const float OX[4] = { X, X + Edge, X + Wide_ - Edge, X + Wide_ }, OY[4] = { Y, Y + Edge, Y + High - Edge, Y + High };
	const float SX[4] = { 0.f, Corner, P.W - Corner, float(P.W) }, SY[4] = { 0.f, Corner, P.H - Corner, float(P.H) };
	for (int32 J = 0; J < 3; ++J)
		for (int32 I = 0; I < 3; ++I)
			if (OX[I + 1] > OX[I] && OY[J + 1] > OY[J])
				Picture(Sheet, OX[I], OY[J], OX[I + 1] - OX[I], OY[J + 1] - OY[J], P.X + SX[I], P.Y + SY[J], SX[I + 1] - SX[I], SY[J + 1] - SY[J], Tint);
}

void FDBUi::Rect(float X, float Y, float Wide_, float High, const FLinearColor& Tint)
{
	Picture(Sheet, X, Y, Wide_, High, DBArt::White.X + 3, DBArt::White.Y + 3, 2, 2, Tint);
}

void FDBUi::Blend(float X, float Y, float Wide_, float High, const FLinearColor& From, const FLinearColor& To, bool bDown)
{
	const float A = X * Unit, B = Y * Unit, C = (X + Wide_) * Unit, D = (Y + High) * Unit;
	const FVector2D At[4] = { { A, B }, { C, B }, { C, D }, { A, D } };
	const FVector2D Plain((DBArt::White.X + 4) / DBArt::SheetW, (DBArt::White.Y + 4) / DBArt::SheetH);
	const FVector2D UV[4] = { Plain, Plain, Plain, Plain };
	const FLinearColor All[4] = { From, bDown ? From : To, To, bDown ? To : From };
	Quad(Sheet, At, UV, All);
}

void FDBUi::Line(float X0, float Y0, float X1, float Y1, float Thick, const FLinearColor& Tint)
{
	const FVector2D A(X0 * Unit, Y0 * Unit), B(X1 * Unit, Y1 * Unit);
	const FVector2D Along = (B - A).GetSafeNormal(), Side(-Along.Y * Thick * .5 * Unit, Along.X * Thick * .5 * Unit);
	const FVector2D At[4] = { A + Side, B + Side, B - Side, A - Side };
	const FVector2D Plain((DBArt::White.X + 4) / DBArt::SheetW, (DBArt::White.Y + 4) / DBArt::SheetH);
	const FVector2D UV[4] = { Plain, Plain, Plain, Plain };
	const FLinearColor All[4] = { Tint, Tint, Tint, Tint };
	Quad(Sheet, At, UV, All);
}

void FDBUi::Meter(const FDBPiece& P, float X, float Y, float Wide_, float High, float Share, float Slant)
{
	Share = FMath::Clamp(Share, 0.f, 1.f);
	if (Share <= 0.f) return;
	const float Long = Wide_ * Share, Cut = FMath::Min(Slant, Long);
	const float A = X * Unit, B = Y * Unit, D = (Y + High) * Unit;
	const FVector2D At[4] = { { A, B }, { (X + Long) * Unit, B }, { (X + Long - Cut) * Unit, D }, { A, D } };
	// The bright leading end of the picture follows the end of the bar.
	const float From = P.X + P.W * (1.f - Share) * .6f;
	const float U0 = From / DBArt::SheetW, U1 = (P.X + P.W) / DBArt::SheetW, V0 = P.Y / DBArt::SheetH, V1 = (P.Y + P.H) / DBArt::SheetH;
	const FVector2D UV[4] = { { U0, V0 }, { U1, V0 }, { U1, V1 }, { U0, V1 } };
	const FLinearColor All[4] = { FLinearColor::White, FLinearColor::White, FLinearColor::White, FLinearColor::White };
	Quad(Sheet, At, UV, All);
}

void FDBUi::Disc(UTexture2D* From, float X, float Y, float Radius, float SX, float SY, float SR, const FLinearColor& Tint, float Share)
{
	constexpr int32 Sides = 64;
	static const TArray<FVector2D> Circle = []()
	{
		TArray<FVector2D> Points;
		for (int32 I = 0; I <= Sides; ++I) Points.Emplace(FMath::Sin(UE_TWO_PI * I / Sides), -FMath::Cos(UE_TWO_PI * I / Sides));
		return Points;
	}();
	if (!From || Share <= 0.f) return;
	Share = FMath::Min(Share, 1.f);
	const FVector2D Size(From->GetSizeX(), From->GetSizeY()), O(X * Unit, Y * Unit), Cut(SX, SY);
	const FLinearColor All[3] = { Tint, Tint, Tint };
	const int32 Count = FMath::CeilToInt(Sides * Share);
	FVector2D Last = Circle[0];
	for (int32 I = 1; I <= Count; ++I)
	{
		const FVector2D Next = I == Count && Share < 1.f ? FVector2D(FMath::Sin(UE_TWO_PI * Share), -FMath::Cos(UE_TWO_PI * Share)) : Circle[I];
		const FVector2D At[3] = { O, O + Last * (Radius * Unit), O + Next * (Radius * Unit) };
		const FVector2D UV[3] = { Cut / Size, (Cut + Last * SR) / Size, (Cut + Next * SR) / Size };
		Tri(From, At, UV, All);
		Last = Next;
	}
}

void FDBUi::Dot(float X, float Y, float Radius, const FLinearColor& Tint)
{
	Disc(Sheet, X, Y, Radius, DBArt::White.X + 4, DBArt::White.Y + 4, 1.f, Tint);
}
