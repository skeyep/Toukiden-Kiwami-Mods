"""Build the installable Windows release from the verified logical delta. No game binaries."""
from delta import *
import subprocess,base64,zipfile,shutil
DEST=TEMP/'package'
SETUP=ROOT/'installer'
def crlf(s):return (s.replace('\r\n','\n').rstrip('\n').replace('\n','\r\n')+'\r\n').encode('utf8')
def bid(x):return base64.b64encode(x).decode('ascii')
def wrapper(action,mode='tools'):
    pre='@echo off\nsetlocal EnableExtensions DisableDelayedExpansion\nchcp 65001 >nul\n'
    if mode=='root':
        return crlf(pre+r'''"%~dp0KiwamiZH\KiwamiZH.exe" launch "%~dp0."
set "result=%errorlevel%"
if not "%result%"=="0" if /i not "%~1"=="--quiet" pause
exit /b %result%''')
    if mode=='inside':
        if action=='remove':
            # The caller disposes only its own locked manager image and its own batch file.
            return crlf(pre+r'''pushd "%~dp0.." || exit /b 1
if /I not "%~1"=="--quiet" (
  echo 卸载简中并保留游戏存档、键位和其他插件？
  choice /C YN /M "Remove KiwamiZH"
  if errorlevel 2 (popd & exit /b 2)
)
"KiwamiZH\KiwamiZH.exe" localremove "%CD%"
if errorlevel 1 (
  popd
  if /i not "%~1"=="--quiet" pause
  exit /b 1
)
(
  del /q "KiwamiZH\KiwamiZH.exe" || exit /b 1
  if exist "KiwamiZH\KiwamiZH.exe" exit /b 1
  popd
  (goto) 2>nul
  del /q "%~f0"
  if exist "%~f0" exit /b 1
  pushd "%~dp0.."
  rd "%~dp0" 2>nul
  popd 2>nul
  if /i not "%~1"=="--quiet" pause
  exit /b 0
)''')
        p='"%~dp0KiwamiZH.exe" '+action+' "%~dp0.."\n'
        end='if /i not "%~1"=="--quiet" pause\n'
    else:
        exe='"%~dp0'+('tools\\' if action=='install' else '')+'KiwamiZH.exe"'
        if action=='remove':
            pre+='if /i not "%~2"=="--quiet" (\n  echo 卸载简中并保留游戏存档、键位和其他插件？\n  choice /C YN /M "Remove KiwamiZH"\n  if errorlevel 2 exit /b 2\n)\n'
        p=exe+' '+action+' "%~1"\n'
        end='if /i not "%~2"=="--quiet" pause\n'
    return crlf(pre+p+'set "result=%errorlevel%"\n'+end+'exit /b %result%\n')
def package(target):
    info=json.loads((ROOT/'evidence/build/release.json').read_text('utf8'))
    require(fsha(DEST/'KiwamiZH.kzd')==info['patch'],'wrong delta')
    require(info['version']==VERSION and info['game']==BUILD,'wrong metadata')
    for rec in info['resources']:
        n=rec['slot']
        require(fsha(OUT/str(n))==rec['sha'],('rebuild delta',n))
    target.mkdir(exist_ok=True,parents=True)
    folder=target/'tools';folder.mkdir(exist_ok=True)
    legal={'licenses/Fonts.txt':crlf((SETUP/'Fonts.txt').read_text('utf8')),'licenses/OFL.txt':crlf((ROOT/'fonts/OFL.txt').read_text('utf8'))}
    readme=b'\xef\xbb\xbf'+crlf((SETUP/'README.txt').read_text('utf8'))
    actions={'启用简中.cmd':'enable','禁用简中.cmd':'disable','卸载简中.cmd':'remove','检查简中.cmd':'check'}
    boot=wrapper('launch','root')
    helper={**legal,'README.txt':readme,**{k:wrapper(v,'inside') for k,v in actions.items()}}
    generated=['using System;using System.Collections.Generic;','static partial class KZ {',
               'const string Ver="'+VERSION+'", PatchHash="'+info['patch']+'";',
               'static readonly byte[] Boot=Convert.FromBase64String("'+bid(boot)+'");']
    generated.append('static readonly Dictionary<string,Tuple<long,string>> Originals=new Dictionary<string,Tuple<long,string>> {')
    for p,n,h in info['files']:generated.append('{"'+p+'",Tuple.Create('+str(n)+'L,"'+h+'")},')
    generated+=['};','static readonly Dictionary<int,string> SlotDigests=new Dictionary<int,string> {']
    for rec in info['resources']:generated.append('{'+str(rec['slot'])+',"'+rec['sha']+'"},')
    generated+=['};','static readonly Dictionary<string,byte[]> Helpers=new Dictionary<string,byte[]> {']
    for p,b in helper.items():generated.append('{"'+p+'",Convert.FromBase64String("'+bid(b)+'")},')
    generated+=['};','}']
    gen=DEST/'Bundle.cs';gen.write_bytes(crlf('\n'.join(generated)))
    compiler=Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    exe=folder/'KiwamiZH.exe'
    subprocess.run([str(compiler),'/nologo','/target:exe','/platform:x64','/optimize+','/warnaserror+','/codepage:65001','/out:'+str(exe),*map(str,sorted(SETUP.glob('*.cs'))),str(gen)],check=True)
    shutil.copyfile(DEST/'KiwamiZH.kzd',folder/'KiwamiZH.kzd')
    entries={'安装简中.cmd':wrapper('install'),'README.txt':readme,
             **{'tools/'+p:b for p,b in legal.items()},
             **{'tools/'+k:wrapper(v) for k,v in {**actions,'深度检查.cmd':'deepcheck'}.items()}}
    for name,b in entries.items():
        path=target/name;path.parent.mkdir(exist_ok=True,parents=True);path.write_bytes(b)
    allowed=set(entries)|{'tools/KiwamiZH.exe','tools/KiwamiZH.kzd'}
    require({f.relative_to(target).as_posix() for f in target.rglob('*') if f.is_file()}==allowed,'package file list mismatch')
    print('Built',target,exe.stat().st_size,'bytes for manager',fsha(exe))
    return sorted(allowed)
def release(target,files):
    p=ROOT/'dist'/('KiwamiZH-'+VERSION+'-Steam-'+BUILD+'.zip')
    p.parent.mkdir(exist_ok=True)
    with zipfile.ZipFile(p,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for f in files:z.write(target/f,f)
    with zipfile.ZipFile(p) as z:
        require(z.testzip() is None and set(z.namelist())==set(files),'broken archive')
        for f in files:require(z.read(f)==(target/f).read_bytes(),f)
    (p.parent/(p.name+'.sha256')).write_text(fsha(p)+'  '+p.name+'\n','utf8')
    print('Release',p,p.stat().st_size,fsha(p))
if __name__=='__main__':
    work=DEST/'install'
    a=package(work)
    if 'release' in sys.argv:release(work,a)
