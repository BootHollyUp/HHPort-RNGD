# Builds the native Android ARM64 engine (libhhccr.so + libopenal.so) from
# upstream/open-commando and packages the bring-up APK (NativeActivity).
# Checks: AArch64, 16 KB LOAD alignment, no unexpected DT_NEEDED, uncompressed
# 16 KB aligned libraries in the APK, no permissions. Device run is separate.
param(
 [string]$Sdk=$env:ANDROID_SDK_ROOT,
 [string]$Jdk=$env:JAVA_HOME,
 [string]$NdkVersion='28.2.13676358',
 [string]$OpenAlSource='',
 [string]$Tools='37.0.0',
 [string]$Platform='android-37.0',
 [int]$Jobs=8,
 [switch]$NoApk,
 [switch]$InputTest,
 # Emulator/bring-up only: android:debuggable, so run-as can copy test data
 # into the app's internal storage. Never for a release build.
 [switch]$Debuggable,
 [switch]$Beta,
 [string]$KeyStore
)
$ErrorActionPreference='Stop'
function Invoke-CheckedTool($exe,[string[]]$arguments) {
 & $exe @arguments
 if($LASTEXITCODE -ne 0){throw "$exe failed ($LASTEXITCODE)"}
}
if(!$Sdk){throw 'Specify the Android SDK root (-Sdk or ANDROID_SDK_ROOT)'}
if(!$OpenAlSource){throw 'Specify -OpenAlSource: an OpenAL Soft source tree (see docs/BUILD_ANDROID.md)'}
$Sdk=(Resolve-Path $Sdk).Path.Replace('\','/')
$OpenAlSource=(Resolve-Path $OpenAlSource).Path.Replace('\','/')
$ndk="$Sdk/ndk/$NdkVersion"
$cm="$Sdk/cmake/3.22.1/bin"
$llvm="$ndk/toolchains/llvm/prebuilt/windows-x86_64/bin"
Push-Location "$PSScriptRoot/.."
try {
 $deps=(Resolve-Path deps).Path.Replace('\','/')
 $b="build/engine-$NdkVersion"
 $apkName='HHPort-RNGD-local.apk'
 if($Beta){
  if($Debuggable){throw 'Beta must not be debuggable'}
  if(!$KeyStore -or !$env:HH_RNGD_PASS){throw 'Supply -KeyStore and HH_RNGD_PASS for beta signing'}
  $apkName='HHPort-RNGD-0.1.0-beta.3.apk'
 }
 Invoke-CheckedTool "$cm/cmake.exe" @('-S','upstream/open-commando','-B',$b,'-G','Ninja',"-DCMAKE_MAKE_PROGRAM=$cm/ninja.exe",
  "-DCMAKE_TOOLCHAIN_FILE=$ndk/build/cmake/android.toolchain.cmake",'-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-26',
  '-DANDROID_STL=c++_static','-DCMAKE_BUILD_TYPE=Release','-DREBEL_ENABLE_DEBUG_MESSAGES=OFF',
  "-DCCR_OPENAL_INCLUDE=$deps","-DCCR_STB_INCLUDE=$deps","-DCCR_OPENAL_SOURCE=$OpenAlSource")
 Invoke-CheckedTool "$cm/ninja.exe" @('-C',$b,'-j',"$Jobs",'Renegade','OpenAL')
 $engine="$b/bin/libhhccr.so"
 $openal=@(Get-ChildItem "$b/openal-soft" -Recurse -Filter 'libopenal.so' | Select-Object -First 1)
 if(!(Test-Path $engine) -or !$openal.Count){throw 'Missing libhhccr.so or libopenal.so'}
 $openal=$openal[0].FullName.Replace('\','/')
 $system='^(libc|libm|libdl|liblog|libandroid|libEGL|libGLESv3|libOpenSLES)\.so$'
 foreach($lib in @($engine,$openal)){
  $elf=& "$llvm/llvm-readelf.exe" -h -lW -d $lib
  if($LASTEXITCODE){throw "readelf failed for $lib"}
  $loads=@($elf | Where-Object {$_ -match '^\s*LOAD\s'})
  if(!($elf -match 'Machine:\s+AArch64') -or !$loads.Count -or ($loads -notmatch '0x4000\s*$')){throw "Unexpected ELF layout in $lib"}
  $needed=@($elf | Where-Object {$_ -match 'NEEDED'} | ForEach-Object {($_ -replace '.*\[(.*)\].*','$1')})
  foreach($n in $needed){ if($n -notmatch $system -and $n -ne 'libopenal.so'){throw "Unexpected dependency $n in $lib"} }
  "{0}: AArch64, {1} LOAD 0x4000, needs {2}" -f (Split-Path $lib -Leaf),$loads.Count,($needed -join ' ')
 }
 $undef=& "$llvm/llvm-nm.exe" -D --undefined-only $engine
 "libhhccr.so imports $(@($undef).Count) dynamic symbols"
 if(!(& "$llvm/llvm-nm.exe" -D --defined-only $engine | Select-String 'ANativeActivity_onCreate')){throw 'ANativeActivity_onCreate not exported'}
 if($NoApk){ 'PASS native build (APK skipped)'; return }

 if(!$Jdk){throw 'Specify JDK 17 (-Jdk or JAVA_HOME) for apksigner'}
 $env:JAVA_HOME=(Resolve-Path $Jdk).Path
 $java="$env:JAVA_HOME/bin"
 $bt="$Sdk/build-tools/$Tools"
 $jar="$Sdk/platforms/$Platform/android.jar"
 $p="$b/apk"
 if(Test-Path $p){Remove-Item -Recurse -Force $p}
 New-Item -ItemType Directory -Path "$p/lib/arm64-v8a" | Out-Null
 Invoke-CheckedTool "$llvm/llvm-strip.exe" @('--strip-unneeded',$engine,'-o',"$p/lib/arm64-v8a/libhhccr.so")
 Invoke-CheckedTool "$llvm/llvm-strip.exe" @('--strip-unneeded',$openal,'-o',"$p/lib/arm64-v8a/libopenal.so")
 Invoke-CheckedTool "$bt/aapt2.exe" @('compile','--dir','engine/res','-o',"$p/res.zip")
 $link=@('link','-I',$jar,"$p/res.zip",'--manifest','engine/AndroidManifest.xml','--min-sdk-version','26',
  '--target-sdk-version','35','--version-code','4','--version-name','0.1.0-beta.3-local','-o',"$p/base.apk")
 if($Beta){
  $link[$link.IndexOf('0.1.0-beta.3-local')]='0.1.0-beta.3'
  $link+=@('--rename-manifest-package','io.github.boothollyup.hhport.rngd')
 }
 if($InputTest){
  if($Beta -or $Debuggable){throw 'Use -InputTest separately'}
  $apkName='HHPort-RNGD-0.1.0-beta.3-test.apk'
  $manifest=(Get-Content engine/AndroidManifest.xml -Raw).Replace('android:label="HHPort RNGD"', 'android:label="HHPort RNGD Test"')
  Set-Content "$p/TestManifest.xml" $manifest -Encoding utf8NoBOM
  $link[$link.IndexOf('engine/AndroidManifest.xml')]="$p/TestManifest.xml"
  $link[$link.IndexOf('0.1.0-beta.3-local')]='0.1.0-beta.3-test'
  $link+=@('--rename-manifest-package','io.github.boothollyup.hhport.rngd.inputtest')
 }
 if($Debuggable){ $link+='--debug-mode'; 'Debuggable APK (bring-up only, not for release)' }
 Invoke-CheckedTool "$bt/aapt2.exe" $link
 # Library, SAF import and native host: javac + d8 into classes.dex.
 $javaSrc=@(Get-ChildItem engine/java -Recurse -Filter *.java | ForEach-Object FullName)
 New-Item -ItemType Directory -Path "$p/classes","$p/dex" | Out-Null
 Invoke-CheckedTool "$java/javac.exe" (@('-source','17','-target','17','-encoding','UTF-8','-Xlint:-options','-classpath',$jar,'-d',"$p/classes")+$javaSrc)
 $classFiles=@(Get-ChildItem "$p/classes" -Recurse -Filter *.class | ForEach-Object FullName)
 Invoke-CheckedTool "$bt/d8.bat" (@('--release','--min-api','26','--lib',$jar,'--output',"$p/dex")+$classFiles)
 Invoke-CheckedTool "$java/jar.exe" @('uf0',"$p/base.apk",'-C',$p,'lib/arm64-v8a/libhhccr.so','-C',$p,'lib/arm64-v8a/libopenal.so','-C',"$p/dex",'classes.dex')
 Invoke-CheckedTool "$bt/zipalign.exe" @('-f','-P','16','4',"$p/base.apk","$p/aligned.apk")
 $key='build/diagnostic.jks'
 $password='pass:android'
 if($Beta){
  $key=(Resolve-Path $KeyStore).Path
  $password='env:HH_RNGD_PASS'
 }elseif(!(Test-Path $key)){
  Invoke-CheckedTool "$java/keytool.exe" @('-genkeypair','-keystore',$key,'-storepass','android','-keypass','android','-alias','probe',
   '-keyalg','RSA','-keysize','2048','-validity','365','-dname','CN=HHPort CCR Diagnostic')
 }
 $apk="$p/$apkName"
 Invoke-CheckedTool "$bt/apksigner.bat" @('sign','--ks',$key,'--ks-pass',$password,'--out',$apk,"$p/aligned.apk")
 Invoke-CheckedTool "$bt/apksigner.bat" @('verify',$apk)
 Invoke-CheckedTool "$bt/zipalign.exe" @('-c','-P','16','4',$apk)
 $perms=& "$bt/aapt.exe" dump permissions $apk
 if($perms -match 'uses-permission'){throw 'Unexpected permission'}
 Copy-Item $apk "build/$apkName" -Force
 "APK build/$apkName SHA-256 $((Get-FileHash $apk).Hash)"
 'PASS native build and APK packaging. Device run pending.'
} finally {Pop-Location}
