#pragma once

#include "CoreMinimal.h"

/**
 * Where feet can go in one town. Spreads out from the street over the finished houses, stalls and steps,
 * a few steps a frame, then finds short natural-looking routes across what it reached.
 * Spots are metres in the town's own frame. Points are world centimetres.
 */
class FDBTownWalk
{
public:
	static constexpr double Size = .72; // metres between footholds

	bool Started() const { return Open_.Num() > 0 || Reached > 0; }
	int32 Count() const { return Reached; }

	void Begin(const FVector& InOrigin, float InYaw, const FBox2D& Extent)
	{
		Origin = InOrigin;
		Frame = FRotator(0, InYaw, 0);
		Corner = Extent.Min;
		Wide = FMath::CeilToInt32((Extent.Max.X - Extent.Min.X) / Size);
		Deep = FMath::CeilToInt32((Extent.Max.Y - Extent.Min.Y) / Size);
		Cells.Init(FCell(), Wide * Deep);
	}

	void Seed(const FVector& From)
	{
		const int32 I = At(Local(From));
		if (I == INDEX_NONE) return;
		Cells[I].Z = float(From.Z);
		Cells[I].Live = true;
		Open_.Add(I);
		Reached = 1;
	}

	/** Test up to Steps footholds. False once there is nowhere new. */
	template <typename TStep>
	bool Spread(TStep&& Step, int32 Steps)
	{
		while (Steps-- > 0)
		{
			if (Head >= Open_.Num()) return false;
			const int32 I = Open_[Head++];
			for (int32 Way = 0; Way < 4; ++Way)
			{
				const int32 J = Beside(I, Way);
				if (J == INDEX_NONE || Cells[I].Tried >> Way & 1) continue;
				Cells[I].Tried |= 1 << Way;
				FVector Landed;
				const FVector From = Point(I);
				FVector To = Flat(Centre(J));
				To.Z = From.Z;
				if (!Step(From, To, Landed)) continue;
				if (!Cells[J].Live)
				{
					Cells[J].Live = true;
					Cells[J].Z = float(Landed.Z);
					Open_.Add(J);
					++Reached;
				}
				else if (FMath::Abs(Cells[J].Z - Landed.Z) > 34.) continue; // another level of the same spot
				Cells[I].Links |= 1 << Way;
				Cells[J].Links |= 1 << (Way ^ 1);
				Cells[J].Tried |= 1 << (Way ^ 1);
			}
		}
		return true;
	}

	template <typename TCost>
	void Weigh(TCost&& Cost)
	{
		for (int32 I = 0; I < Cells.Num(); ++I) Cells[I].Cost += Cost(Centre(I));
	}

	void Block(const FVector2D& Spot, float Radius)
	{
		Around(Spot, Radius, [this](int32 I) { Cells[I].Live = false; });
	}

	/** Someone usually stands here: walk round rather than through. */
	void Crowd(int32 Cell)
	{
		Around(Centre(Cell), .8f, [this](int32 I) { Cells[I].Cost += 2.2f; });
	}

	/** Keep only what can still be reached on foot from the largest open part. */
	void Join()
	{
		TArray<int32> Part;
		Part.Init(INDEX_NONE, Cells.Num());
		int32 Best = INDEX_NONE, Most = 0, Parts = 0;
		TArray<int32> Queue;
		for (int32 S = 0; S < Cells.Num(); ++S)
		{
			if (!Cells[S].Live || Part[S] != INDEX_NONE) continue;
			Queue.Reset();
			Queue.Add(S);
			Part[S] = Parts;
			for (int32 K = 0; K < Queue.Num(); ++K) for (int32 Way = 0; Way < 4; ++Way)
			{
				const int32 J = Next(Queue[K], Way);
				if (J == INDEX_NONE || Part[J] != INDEX_NONE) continue;
				Part[J] = Parts;
				Queue.Add(J);
			}
			if (Queue.Num() > Most) { Most = Queue.Num(); Best = Parts; }
			++Parts;
		}
		Free.Reset();
		for (int32 I = 0; I < Cells.Num(); ++I)
		{
			Cells[I].Live = Cells[I].Live && Part[I] == Best;
			if (Cells[I].Live) Free.Add(I);
		}
		Reached = Free.Num();
	}

	/** The closest foothold within Range metres. */
	int32 Near(const FVector2D& Spot, float Range) const
	{
		int32 Best = INDEX_NONE;
		double Least = FMath::Square(Range);
		Around(Spot, Range, [&](int32 I)
		{
			const double D = (Centre(I) - Spot).SizeSquared();
			if (Cells[I].Live && D <= Least) { Least = D; Best = I; }
		});
		return Best;
	}

	bool Open(const FVector2D& Spot) const { const int32 I = At(Spot); return I != INDEX_NONE && Cells[I].Live; }
	float Height(int32 I) const { return Cells[I].Z; }
	FVector Point(int32 I) const { FVector P = Flat(Centre(I)); P.Z = Cells[I].Z; return P; }
	FVector Any(float Fraction) const { return Free.Num() ? Point(Free[FMath::Clamp(int32(Fraction * Free.Num()), 0, Free.Num() - 1)]) : Origin; }

	FVector2D Local(const FVector& P) const
	{
		const FVector D = Frame.UnrotateVector(FVector(P.X - Origin.X, P.Y - Origin.Y, 0.));
		return FVector2D(D.X * .01, D.Y * .01);
	}

	/** Height between footholds, so nobody bobs over cobbles or snaps up a step. */
	double Floor(const FVector& P) const
	{
		const FVector2D S = Local(P);
		const double X = (S.X - Corner.X) / Size - .5, Y = (S.Y - Corner.Y) / Size - .5;
		const int32 X0 = FMath::FloorToInt32(X), Y0 = FMath::FloorToInt32(Y);
		double Sum = 0., Weight = 0.;
		for (int32 K = 0; K < 4; ++K)
		{
			const int32 CX = X0 + (K & 1), CY = Y0 + (K >> 1);
			if (CX < 0 || CY < 0 || CX >= Wide || CY >= Deep || !Cells[CY * Wide + CX].Live) continue;
			const double W = (1. - FMath::Abs(X - CX)) * (1. - FMath::Abs(Y - CY)) + 1.e-4;
			Sum += Cells[CY * Wide + CX].Z * W;
			Weight += W;
		}
		return Weight > 0. ? Sum / Weight : P.Z;
	}

	bool Route(const FVector& From, const FVector& To, TArray<FVector>& Out)
	{
		const int32 A = Near(Local(From), 2.5f), B = Near(Local(To), 1.5f);
		if (A == INDEX_NONE || B == INDEX_NONE) return false;
		if (A == B) { Out.Add(To); return true; }
		Spent.Init(1.e9f, Cells.Num());
		Back.Init(INDEX_NONE, Cells.Num());
		auto Guess = [&](int32 I) { return float((Centre(I) - Centre(B)).Size()); };
		struct FStep { float Total; int32 Cell; };
		auto Less = [](const FStep& L, const FStep& R) { return L.Total < R.Total; };
		TArray<FStep> Heap;
		Spent[A] = 0.f;
		Heap.HeapPush(FStep{Guess(A), A}, Less);
		while (Heap.Num())
		{
			FStep Here;
			Heap.HeapPop(Here, Less);
			const int32 I = Here.Cell;
			if (I == B) break;
			if (Here.Total > Spent[I] + Guess(I) + 1.e-3f) continue;
			for (int32 K = 0; K < 8; ++K)
			{
				int32 J;
				if (K < 4) J = Next(I, K);
				else
				{
					// Cut a corner only when both ways round it are open.
					const int32 X = Next(I, K & 1), Y = Next(I, 2 + (K >> 1 & 1));
					if (X == INDEX_NONE || Y == INDEX_NONE) continue;
					J = Next(X, 2 + (K >> 1 & 1));
					if (J == INDEX_NONE || Next(Y, K & 1) != J) continue;
				}
				if (J == INDEX_NONE) continue;
				const float Cost = Spent[I] + float(Size) * (K < 4 ? 1.f : 1.41421f) * (1.f + Cells[J].Cost);
				if (Cost >= Spent[J]) continue;
				Spent[J] = Cost;
				Back[J] = I;
				Heap.HeapPush(FStep{Cost + Guess(J), J}, Less);
			}
		}
		if (Back[B] == INDEX_NONE) return false;
		TArray<int32> Chain;
		for (int32 I = B; I != INDEX_NONE; I = Back[I]) Chain.Insert(I, 0);
		// Pull the route tight, but not across a crowd or down the middle of the lane it avoided.
		for (int32 K = 0; K < Chain.Num() - 1;)
		{
			int32 Far = K + 1;
			for (int32 J = FMath::Min(K + 14, Chain.Num() - 1); J > K + 1; --J) if (Clear(Chain[K], Chain[J], Spent[Chain[J]] - Spent[Chain[K]])) { Far = J; break; }
			Out.Add(Point(Chain[Far]));
			K = Far;
		}
		Out.Last() = FVector(To.X, To.Y, Out.Last().Z);
		return true;
	}

private:
	struct FCell { float Z = 0.f, Cost = 0.f; uint8 Links = 0, Tried = 0; bool Live = false; };
	TArray<FCell> Cells;
	TArray<int32> Open_, Free, Back;
	TArray<float> Spent;
	int32 Head = 0, Reached = 0, Wide = 0, Deep = 0;
	FVector Origin = FVector::ZeroVector;
	FRotator Frame = FRotator::ZeroRotator;
	FVector2D Corner = FVector2D::ZeroVector;

	FVector Flat(const FVector2D& Spot) const { return Origin + Frame.RotateVector(FVector(Spot.X * 100., Spot.Y * 100., 0.)); }
	FVector2D Centre(int32 I) const { return Corner + FVector2D((I % Wide + .5) * Size, (I / Wide + .5) * Size); }

	int32 At(const FVector2D& Spot) const
	{
		const int32 X = FMath::FloorToInt32((Spot.X - Corner.X) / Size), Y = FMath::FloorToInt32((Spot.Y - Corner.Y) / Size);
		return X < 0 || Y < 0 || X >= Wide || Y >= Deep ? INDEX_NONE : Y * Wide + X;
	}

	int32 Beside(int32 I, int32 Way) const // +X, -X, +Y, -Y
	{
		const int32 X = I % Wide + (Way == 0) - (Way == 1), Y = I / Wide + (Way == 2) - (Way == 3);
		return X < 0 || Y < 0 || X >= Wide || Y >= Deep ? INDEX_NONE : Y * Wide + X;
	}

	int32 Next(int32 I, int32 Way) const
	{
		if (!(Cells[I].Links >> Way & 1)) return INDEX_NONE;
		const int32 J = Beside(I, Way);
		return J != INDEX_NONE && Cells[J].Live ? J : INDEX_NONE;
	}

	template <typename TDo>
	void Around(const FVector2D& Spot, float Radius, TDo&& Do) const
	{
		const int32 X0 = FMath::Max(0, FMath::FloorToInt32((Spot.X - Radius - Corner.X) / Size)), X1 = FMath::Min(Wide - 1, FMath::FloorToInt32((Spot.X + Radius - Corner.X) / Size));
		const int32 Y0 = FMath::Max(0, FMath::FloorToInt32((Spot.Y - Radius - Corner.Y) / Size)), Y1 = FMath::Min(Deep - 1, FMath::FloorToInt32((Spot.Y + Radius - Corner.Y) / Size));
		for (int32 Y = Y0; Y <= Y1; ++Y) for (int32 X = X0; X <= X1; ++X)
			if ((Centre(Y * Wide + X) - Spot).SizeSquared() <= FMath::Square(Radius + .2)) Do(Y * Wide + X);
	}

	/** Can someone walk straight from A to B, for no more than the winding way costs? */
	bool Clear(int32 A, int32 B, float Most) const
	{
		const FVector2D From = Centre(A), To = Centre(B);
		const double Reach = (To - From).Size();
		const int32 Steps = FMath::CeilToInt32(Reach / (Size * .25));
		int32 Last = A;
		float Cost = 0.f;
		for (int32 K = 1; K <= Steps; ++K)
		{
			const int32 I = At(From + (To - From) * (double(K) / Steps));
			if (I == INDEX_NONE || !Cells[I].Live) return false;
			Cost += float(Reach / Steps) * (1.f + Cells[I].Cost);
			if (I == Last) continue;
			bool Joined = false;
			for (int32 Way = 0; Way < 4 && !Joined; ++Way)
			{
				const int32 J = Next(Last, Way);
				if (J == I) Joined = true;
				// A diagonal step needs both corners, as it does when searching.
				else if (J != INDEX_NONE && Way < 2) for (int32 Turn = 2; Turn < 4; ++Turn) if (Next(J, Turn) == I && Next(Last, Turn) != INDEX_NONE) Joined = true;
			}
			if (!Joined) return false;
			Last = I;
		}
		return Cost <= Most * 1.12f + .05f;
	}
};
