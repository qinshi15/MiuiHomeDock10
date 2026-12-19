#!/system/bin/sh
# Build MiuiHome Dock10 (Zygisk Next) module
set -e
cd "$(dirname "$0")"
j=/usr/lib/jvm/java-25-openjdk-arm64/include
flags="-Isrc -I$j -I$j/linux -std=c++17 -Os -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fvisibility=hidden -fno-use-cxa-atexit -fno-builtin -fPIC"
g++ $flags -nostdlib -shared -Wl,-z,max-page-size=16384,-z,now,-z,relro,-soname,libdock10.so \
  -o out/libdock10.so src/main.cpp -Wl,--no-as-needed libs/liblog.so libs/libcstub.so
echo "built out/libdock10.so"
python3 - <<'PY'
import zipfile,os
pkg='out/pkg'
os.makedirs(pkg+'/lib/arm64-v8a',exist_ok=True)
import shutil
shutil.copy('out/libdock10.so',pkg+'/lib/arm64-v8a/libdock10.so')
for f in ['module.prop','zn_modules.txt','action.sh','customize.sh','values.txt']:
    shutil.copy(f,pkg+'/'+f)
if os.path.exists('out/MiuiHomeDock10.zip'): os.remove('out/MiuiHomeDock10.zip')
with zipfile.ZipFile('out/MiuiHomeDock10.zip','w',zipfile.ZIP_DEFLATED) as z:
    for root,_,files in os.walk(pkg):
        for f in files:
            p=os.path.join(root,f); z.write(p,os.path.relpath(p,pkg))
print('packed out/MiuiHomeDock10.zip')
PY
