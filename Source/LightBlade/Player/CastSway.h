#pragma once

#include <string>
#include <vector>

/** Hair, capes and skirts of the hero cast, moved as chains of points. Free of engine types, so it can be tested alone. Centimetres. */
namespace dbsway
{
	struct Vec { float X = 0.f, Y = 0.f, Z = 0.f; };
	struct Quat { float X = 0.f, Y = 0.f, Z = 0.f, W = 1.f; };
	struct Pose { Quat Turn; Vec Place; };
	struct Bone { std::string Name; int Parent = -1; Pose Rest; };

	class Sway
	{
	public:
		/** Finds the chains: bones named sim_<chain>_<number>, parents listed before children. */
		void Build(const std::vector<Bone>& Rig);
		/** Hangs everything afresh, after a journey or while hidden. */
		void Reset() { bStarted = false; }
		/** Locals holds the animated pose of the whole rig; the chain bones in it are replaced. World places the rig in the level. */
		void Step(float Seconds, const Pose& World, std::vector<Pose>& Locals);
		int Count() const { return int(Chains.size()); }

	private:
		struct Nature { float Pull, Hang, Drag, Calm; };
		struct Chain
		{
			std::vector<int> Bones;
			std::vector<Vec> Rest, Now, Speed;	// one point more than there are bones
			std::vector<float> Room;			// how close each point may come to each limb
			Nature Kind;
			int Anchor = -1;
		};
		struct Limb { int From, To; float Radius, Beyond; };
		static Nature KindOf(const std::string& Name);
		std::vector<Bone> Bones;
		std::vector<Pose> Bind, Placed;
		std::vector<Vec> Was;
		std::vector<Chain> Chains;
		std::vector<Limb> Limbs;
		Vec LastPlace;
		float Clock = 0.f;
		bool bStarted = false;
	};
}
