@echo off
rem Shared by the default launcher and the full-resolution gameplay checks.
rem A narrower reconstruction kernel keeps the edges of moving straps and blades
rem distinct. Heavy sharpening after reconstruction rims them with black pixels.
rem The narrower TAA input filter also reduces transient dark specks on
rem the moving wolf and spider. Keep UE's original mode in test-motion.
set "DETAIL=sg.ShadowQuality 1,sg.PostProcessQuality 1,sg.EffectsQuality 1,r.SSR.Quality 0,r.AmbientOcclusionLevels 1,r.AmbientOcclusionMaxQuality 45,r.ShadowQuality 3,r.Shadow.MaxCSMResolution 1024,r.BloomQuality 2,r.LightShaftQuality 0,r.SkyAtmosphere.FastSkyLUT 1,r.DepthOfFieldQuality 0,r.SceneColorFringeQuality 0,r.ScreenPercentage 100,r.TemporalAA.Quality 1,r.TemporalAAFilterSize 0.84,r.TemporalAACurrentFrameWeight 0.085,r.Tonemapper.Sharpen 0.12"
exit /b 0
