#pragma once

namespace dblade
{
// Each direction falls back independently for devices that only send
// ordinary Unreal input events. A hardware release wins over a stale repeat.
class ArrowState
{
	int Known = 0, Pressed = 0;
public:
	void Raw(int Index, bool Down)
	{
		const int Mask = 1 << Index;
		Known |= Mask;
		if (Down) Pressed |= Mask;
		else Pressed &= ~Mask;
	}
	bool Held(int Index, bool UnrealDown) const
	{
		const int Mask = 1 << Index;
		return (Known & Mask) ? (Pressed & Mask) != 0 : UnrealDown;
	}
	void Clear() { Known = Pressed = 0; }
};
}
