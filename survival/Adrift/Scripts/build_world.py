# 언리얼 에디터에서 실행: 텍스처·머티리얼·메시·섬 레벨 생성 후 종료
#   UnrealEditor.exe Adrift.uproject -ExecutePythonScript="Scripts/build_world.py"
import unreal
ok = unreal.AdriftWorldBuilder.build_all(True)
unreal.log("ADRIFT build_all: %s" % ok)
unreal.SystemLibrary.quit_editor()
