@echo off
rem Low-load mode: 1280x720, 30 FPS cap, medium quality, below-normal priority
start "" /belownormal "C:\Users\lenovo\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Adrift\Adrift.uproject" -game -windowed -ResX=1280 -ResY=720 -ExecCmds="t.MaxFPS 30, sg.ResolutionQuality 70, sg.ShadowQuality 1, sg.GlobalIlluminationQuality 1, sg.ReflectionQuality 1, sg.PostProcessQuality 1, sg.EffectsQuality 1, sg.FoliageQuality 1, sg.ViewDistanceQuality 2, r.VolumetricFog 0"
