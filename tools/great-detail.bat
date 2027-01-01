@echo off
rem Detail for a PC with a strong graphics card, used with -GreatCard.
rem   high    12 GB of video memory or more, a card with ray tracing units (the default)
rem   max     the finest picture, for 16 GB and a top card
rem   light   8 GB, or a card without ray tracing units: traced in software, ordinary shadow maps
rem The sizes are starting points. Nobody has run them on such a card yet.
set "GREAT_HIGH=sg.ViewDistanceQuality 3,sg.AntiAliasingQuality 3,sg.ShadowQuality 3,sg.GlobalIlluminationQuality 3,sg.ReflectionQuality 3,sg.PostProcessQuality 3,sg.TextureQuality 3,sg.EffectsQuality 3,sg.FoliageQuality 3,sg.ShadingQuality 3,r.ScreenPercentage 100,r.AntiAliasingMethod 4,r.Tonemapper.Sharpen 0.3,r.MaxAnisotropy 16,r.Lumen.HardwareRayTracing 1,r.Shadow.Virtual.Enable 1,r.Shadow.Virtual.MaxPhysicalPages 8192,r.VolumetricFog.GridPixelSize 8,r.VolumetricFog.GridSizeZ 128"
set "GREAT_MAX=sg.ViewDistanceQuality 4,sg.AntiAliasingQuality 4,sg.ShadowQuality 4,sg.GlobalIlluminationQuality 4,sg.ReflectionQuality 4,sg.PostProcessQuality 4,sg.TextureQuality 4,sg.EffectsQuality 4,sg.FoliageQuality 4,sg.ShadingQuality 4,r.ScreenPercentage 100,r.AntiAliasingMethod 4,r.Tonemapper.Sharpen 0.3,r.MaxAnisotropy 16,r.Lumen.HardwareRayTracing 1,r.Lumen.HardwareRayTracing.LightingMode 2,r.Shadow.Virtual.Enable 1,r.Shadow.Virtual.MaxPhysicalPages 16384,r.VolumetricFog.GridPixelSize 4,r.VolumetricFog.GridSizeZ 160"
set "GREAT_LIGHT=sg.ViewDistanceQuality 3,sg.AntiAliasingQuality 3,sg.ShadowQuality 3,sg.GlobalIlluminationQuality 3,sg.ReflectionQuality 2,sg.PostProcessQuality 3,sg.TextureQuality 3,sg.EffectsQuality 3,sg.FoliageQuality 3,sg.ShadingQuality 3,r.ScreenPercentage 100,r.AntiAliasingMethod 4,r.Tonemapper.Sharpen 0.3,r.MaxAnisotropy 16,r.Lumen.HardwareRayTracing 0,r.Shadow.Virtual.Enable 0,r.Shadow.MaxCSMResolution 4096,r.VolumetricFog.GridPixelSize 8,r.VolumetricFog.GridSizeZ 96"
set "DETAIL=%GREAT_HIGH%"
if /I "%~1"=="max" set "DETAIL=%GREAT_MAX%"
if /I "%~1"=="light" set "DETAIL=%GREAT_LIGHT%"
exit /b 0
