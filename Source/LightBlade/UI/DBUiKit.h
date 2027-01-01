#pragma once

#include "CoreMinimal.h"
#include "UI/DBUiAtlas.h"

class UCanvas;
class UTexture2D;
struct FCanvasUVTri;

enum class EDBAlign : uint8 { Left, Centre, Right };

/** Baked lettering, so text is sharp at every window size and needs no font asset. */
struct FDBLetters
{
	struct FGlyph { int16 X, Y, W, H, Left, Top, Advance; };
	TArray<int32> Sizes;
	TArray<FGlyph> Glyphs;
	TArray<int8> Kerning;
	int32 Faces = 0, Count = 0;
	int16 Lookup[128];
	TMap<TCHAR, int32> Extra;

	bool Load(const FString& File);
	int32 Find(TCHAR Letter) const;
	const FGlyph& Glyph(int32 Face, int32 Size, int32 Letter) const { return Glyphs[(Face * Sizes.Num() + Size) * Count + Letter]; }
	/** 1/256 of the letter size. */
	int32 Kern(int32 Face, int32 A, int32 B) const { return Kerning[(Face * Count + A) * Count + B]; }
	/** Nearest baked size, and the scale that is still needed. */
	int32 Nearest(float Pixels, float& Scale) const;
};

/**
 * Draws the interface in design pixels: the screen is always 1080 high, or 1920 wide when it is narrow.
 * Pictures from one sheet are sent to the canvas together.
 */
struct FDBUi
{
	UCanvas* Canvas = nullptr;
	UTexture2D* Sheet = nullptr;
	UTexture2D* Lettering = nullptr;
	const FDBLetters* Letters = nullptr;
	float Unit = 1.f, W = 1920.f, H = 1080.f, Alpha = 1.f;
	FVector2D Mouse = FVector2D(-1.f, -1.f);
	TArray<FCanvasUVTri> Waiting;
	UTexture2D* Bound = nullptr;

	void Begin(UCanvas* InCanvas, float InUnit);
	void Flush();
	bool Over(float X, float Y, float Wide, float High) const;

	void Tri(UTexture2D* Picture, const FVector2D* At, const FVector2D* UV, const FLinearColor* Tint);
	void Quad(UTexture2D* Picture, const FVector2D* At, const FVector2D* UV, const FLinearColor* Tint);
	/** Part of any picture, in its own pixels. */
	void Picture(UTexture2D* From, float X, float Y, float Wide, float High, float SX, float SY, float SW, float SH, const FLinearColor& Tint = FLinearColor::White);
	void Piece(const FDBPiece& P, float X, float Y, float Wide, float High, const FLinearColor& Tint = FLinearColor::White);
	void Mirror(const FDBPiece& P, float X, float Y, float Wide, float High, bool bAcross, bool bDown, const FLinearColor& Tint = FLinearColor::White);
	void Middle(const FDBPiece& P, float X, float Y, float Wide, float High, const FLinearColor& Tint = FLinearColor::White) { Piece(P, X - Wide * .5f, Y - High * .5f, Wide, High, Tint); }
	void Turned(const FDBPiece& P, float X, float Y, float Size, const FVector2D& Up, const FLinearColor& Tint = FLinearColor::White);
	/** Nine-slice. Corner is in sheet pixels and Scale is design pixels for each sheet pixel. */
	void Slice(const FDBPiece& P, float Corner, float Scale, float X, float Y, float Wide, float High, const FLinearColor& Tint = FLinearColor::White);
	void Rect(float X, float Y, float Wide, float High, const FLinearColor& Tint);
	void Blend(float X, float Y, float Wide, float High, const FLinearColor& From, const FLinearColor& To, bool bDown);
	void Line(float X0, float Y0, float X1, float Y1, float Thick, const FLinearColor& Tint);
	/** A slanted-end meter fill, as on the reference bars. */
	void Meter(const FDBPiece& P, float X, float Y, float Wide, float High, float Share, float Slant = 0.f);
	/** A circle, or a clockwise sector of one, cut from a picture. Radius and centre of the cut are in picture pixels. */
	void Disc(UTexture2D* From, float X, float Y, float Radius, float SX, float SY, float SR, const FLinearColor& Tint = FLinearColor::White, float Share = 1.f);
	void Dot(float X, float Y, float Radius, const FLinearColor& Tint);

	/** Y is the middle of the capital letters. Returns the width. */
	float Text(const FString& Words, float X, float Y, float Size, const FLinearColor& Tint, EDBAlign Align = EDBAlign::Left, bool bBold = false, float Shadow = .75f);
	float Wide(const FString& Words, float Size, bool bBold = false) const;
	/** Wraps to a width. Y is the middle of the first line. Returns the height used. */
	float Lines(const FString& Words, float X, float Y, float Width, float Size, const FLinearColor& Tint, bool bDraw = true, EDBAlign Align = EDBAlign::Left);

private:
	float Run(const FString& Words, float X, float Y, float Size, const FLinearColor* Tint, bool bBold) const;
	void Put(const FString& Words, float X, float Y, float Size, const FLinearColor& Tint, bool bBold);
};

namespace DBUi
{
	/** Loads a picture from SourceAssets/UI with a full set of smaller copies. */
	UTexture2D* Load(const TCHAR* File, bool bSmoothZoom);
	FString Grouped(int32 Value);
	inline FLinearColor Shade(uint8 R, uint8 G, uint8 B, float A = 1.f) { return FLinearColor::FromSRGBColor(FColor(R, G, B)).CopyWithNewOpacity(A); }
	inline FLinearColor Fade(FLinearColor Tint, float A) { Tint.A *= A; return Tint; }
}
