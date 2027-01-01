"""Use one temporary review scene for both rosters."""
import os
from pathlib import Path
p=Path(__file__).with_name('detail_review.py')
os.environ.update(ART_SET='Dread',ART_NAMES='SK_FrostHowler,SK_HartBlight,SK_GrieverRot,SK_FenHowler,SK_OssuaryHound,SK_Thornwidow,SK_CoalWhelp,SK_BlackthornLord,SK_GrieverHollow,SK_HartWarden,SK_ShroudVeil,SK_VesperTalon')
exec(compile(p.read_text(encoding="utf-8-sig"),str(p),"exec"))
out=out.parent/'Faces'
out.mkdir(exist_ok=True)
for n in 'KaelenTrailClose,SmithMasterClose,HealerMasterClose,FarmerMasterClose,HunterMasterClose,InnkeeperMasterClose,ElderMasterClose,MerchantMasterClose,StablehandMasterClose,GuardMasterClose,WayfarerMasterClose'.split(','):detail(n)
