"""Build both isolated, standalone Win64 variants on the developer PC."""
from __future__ import annotations
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import venv

ROOT=Path(__file__).resolve().parent
NAME='Metro_Moral_Tracker'
OVERLAY_NAME='Metro_Moral_Tracker_Browser_Overlay'
TARGETS=((NAME,'live_tracker.py',()),
         (OVERLAY_NAME,'steam_overlay.py',('overlay.html','overlay.css','overlay.js','webcam.html','webcam.css','webcam.js')))


def command(args,*,env=None,timeout=None):
    args=[str(a) for a in args]
    print('> '+subprocess.list2cmdline(args),flush=True)
    subprocess.run(args,cwd=ROOT,env=env,check=True,timeout=timeout)


def verify_pe(path):
    with path.open('rb') as f:
        hdr=f.read(64)
        if len(hdr)!=64 or hdr[:2]!=b'MZ':
            raise ValueError('Keine Windows-Programmdatei.')
        off=struct.unpack_from('<I',hdr,0x3c)[0]
        if off>path.stat().st_size-96:
            raise ValueError('Ungültiger PE-Header.')
        f.seek(off)
        pe=f.read(96)
    if pe[:4]!=b'PE\x00\x00' or struct.unpack_from('<H',pe,4)[0]!=0x8664:
        raise ValueError('Keine x64-Windows-EXE.')
    if struct.unpack_from('<H',pe,24)[0]!=0x20b or struct.unpack_from('<H',pe,24+68)[0]!=2:
        raise ValueError('Die EXE ist kein 64-Bit-Windows-GUI-Programm.')


def pyinstaller_args(py,stage,base=None,*,name=NAME,entry='live_tracker.py',extra_data=()):
    # Spec file lives in a temporary directory, so data and entry point need
    # absolute source paths rather than paths relative to the spec.
    base=Path(sys.base_prefix) if base is None else Path(base)
    args=[py,'-m','PyInstaller','--noconfirm','--onefile','--windowed','--noupx',
          '--name',name,'--add-data',str(ROOT/'chapter_catalog.json')+':.',
          '--add-data',str(ROOT/'moral_hints.json')+':.',
          '--distpath',stage/'dist','--workpath',stage/'work','--specpath',stage]
    # Preserve license notices from the CPython/optional Tcl/Tk installation.
    license_paths=[(base/'LICENSE.txt','licenses/python'),
                   (base/'tcl'/'tcl8.6'/'license.terms','licenses/tcl'),
                   (base/'tcl'/'tk8.6'/'license.terms','licenses/tk')]
    for source,dest in license_paths:
        if source.is_file():
            args.extend(['--add-data',str(source)+':'+dest])
    args.extend(['--add-data',str(ROOT/'THIRD_PARTY_NOTICES.md')+':licenses'])
    # Include license files shipped in the PyInstaller wheel metadata.
    site_packages=stage/'venv'/'Lib'/'site-packages'
    for metadata in sorted(site_packages.glob('pyinstaller-*.dist-info')):
        for license_file in sorted((metadata/'licenses').rglob('*')):
            if license_file.is_file():
                relative=license_file.relative_to(metadata/'licenses')
                args.extend(['--add-data',str(license_file)+':licenses/pyinstaller/'+relative.parent.as_posix()])
    for data in extra_data:
        args.extend(['--add-data',str(ROOT/data)+':.'])
    args.append(str(ROOT/entry))
    return args


def build():
    if sys.platform!='win32' or struct.calcsize('P')!=8:
        raise RuntimeError('Der Build benötigt 64-Bit-Python auf Windows.')
    if not (3,11)<=sys.version_info[:2]<=(3,14):
        raise RuntimeError('Bitte 64-Bit-Python 3.11 bis 3.14 verwenden.')
    print('Metro Moral Tracker – beide Windows-Varianten erstellen',flush=True)
    print('Der Build lädt PyInstaller aus PyPI. Keine Installation oder Änderungen am Spiel.',flush=True)
    build_root=ROOT/'_build'
    build_root.mkdir(exist_ok=True)
    stage=Path(tempfile.mkdtemp(prefix='metro-',dir=build_root))
    env=os.environ.copy()
    # Do not let an externally configured PYTHONPATH change bundled imports.
    for key in ('PYTHONPATH','PYTHONHOME'):
        env.pop(key,None)
    env['PYINSTALLER_CONFIG_DIR']=str(stage/'pyinstaller-cache')
    env['PYTHONUTF8']='1'
    print('\n[1/5] Isolierte Python-Umgebung',flush=True)
    # A fresh venv avoids using globally installed PyInstaller or altering it.
    venv.EnvBuilder(with_pip=True).create(stage/'venv')
    py=stage/'venv'/'Scripts'/'python.exe'
    command([py,'-m','pip','install','--disable-pip-version-check','--only-binary=:all:',
             '--require-virtualenv','-r',ROOT/'requirements-build.txt'],env=env)
    print('\n[2/5] Programmtests vor dem Build',flush=True)
    command([py,'-m','unittest','discover','-v'],env=env)
    for name,entry,data in TARGETS:
        command([py,entry,'--self-test'],env=env,timeout=90)
    print('\n[3/5] Beide Windows-EXEs werden erstellt',flush=True)
    executables=[]
    for name,entry,data in TARGETS:
        args=pyinstaller_args(py,stage,name=name,entry=entry,extra_data=data)
        command(args,env=env,timeout=600)
        exe=stage/'dist'/(name+'.exe')
        verify_pe(exe)
        executables.append(exe)
    print('\n[4/5] Beide fertigen EXEs separat starten und automatisch prüfen',flush=True)
    for exe in executables:
        command([exe,'--self-test'],env=env,timeout=120)
    print('\n[5/5] Geprüfte EXEs bereitstellen',flush=True)
    dest=ROOT/'Fertig'
    dest.mkdir(exist_ok=True)
    checksums=[]
    for exe in executables:
        target=dest/exe.name
        tmp=dest/(exe.name+'.tmp')
        try:
            shutil.copy2(exe,tmp)
            verify_pe(tmp)
            os.replace(tmp,target)
        finally:
            if tmp.exists():
                tmp.unlink()
        with target.open('rb') as f:
            sha=hashlib.file_digest(f,'sha256').hexdigest()
        checksums.append(f'{sha}  {target.name}\n')
        size=target.stat().st_size
        print('Datei: '+str(target),flush=True)
        print(f'Größe: {size/1024/1024:.1f} MiB',flush=True)
        print('SHA256: '+sha,flush=True)
    (dest/'SHA256SUMS.txt').write_text(''.join(checksums),encoding='ascii')
    print('\nBUILD ERFOLGREICH – beide EXEs getestet',flush=True)
    print('Nur die gewünschte EXE weitergeben. Python ist jeweils enthalten.',flush=True)
    # Keep Failed builds for diagnostics; remove this successful build's
    # intermediates only. Existing output from an earlier build stays intact.
    try:
        shutil.rmtree(stage)
    except OSError:
        print('Hinweis: Temporärer Build-Ordner konnte nicht ganz entfernt werden.',flush=True)


if __name__=='__main__':
    try:
        build()
    except Exception as exc:
        print('\nBUILD FEHLGESCHLAGEN: '+str(exc),file=sys.stderr,flush=True)
        print('Bitte die gesamte Fehlermeldung im Fenster kopieren. Eine ggf. vorhandene ältere EXE wurde nicht als neuer Build freigegeben.',file=sys.stderr,flush=True)
        sys.exit(1)
