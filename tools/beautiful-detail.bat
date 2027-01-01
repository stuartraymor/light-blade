@echo off
rem Beautiful mode: the picture first, frame rate second. Used by the ordinary
rem launchers together with -CinematicFrontier, which turns on volumetric fog,
rem three long shadow cascades and full-detail trees and rocks in the game code.
rem native-detail.bat keeps the faster settings for the checks and fast launchers.
set "DETAIL=sg.ShadowQuality 3,sg.PostProcessQuality 3,sg.EffectsQuality 3,sg.FoliageQuality 3,sg.TextureQuality 3,sg.ViewDistanceQuality 3,r.ScreenPercentage 100,r.Tonemapper.Sharpen 0.4,r.VolumetricFog.GridPixelSize 12,r.VolumetricFog.GridSizeZ 64,r.Shadow.DistanceScale 1.6,r.MaxAnisotropy 8"
exit /b 0
