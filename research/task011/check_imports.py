"""Compare actual upstream SYS import names to existing Server PE JSON metadata.
Usage: python check_imports.py <drivers.zip> <server-metadata.zip>
Requires llvm-objdump. No Windows execution; name closure only.
"""
import hashlib, json, pathlib, re, subprocess, sys, tempfile, zipfile

def digest(p): return hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()

def check(driver_zip, server_zip):
    modules = {}
    with zipfile.ZipFile(server_zip) as z:
        for name in z.namelist():
            if re.search(r'/server-.*\.json$', name, re.I):
                d = json.loads(z.read(name).decode('utf-8-sig'))
                mod = name.rsplit('/',1)[-1][7:].rsplit('-',1)[0].lower()
                assert mod not in modules, mod
                modules[mod] = d
    report = {'driver_zip_sha256': digest(driver_zip), 'metadata_zip_sha256': digest(server_zip), 'drivers': []}
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(driver_zip) as z:
        for name in sorted(z.namelist()):
            if not name.lower().endswith('.sys'): continue
            p = pathlib.Path(tmp)/pathlib.Path(name).name
            p.write_bytes(z.read(name))
            text = subprocess.check_output(['llvm-objdump','-p',str(p)],text=True)
            assert 'The Import Tables:' in text
            text=text.split('The Import Tables:',1)[1].split('The Export Tables:',1)[0]
            groups={};mod=None
            for line in text.splitlines():
                m=re.search(r'DLL Name: (\S+)',line)
                if m: mod=m[1].lower();groups[mod]=[];continue
                m=re.match(r'^\s*\d+\s+(\S+)\s*$',line)
                if m and mod: groups[mod].append(m[1])
            assert groups and all(groups.values()), name
            result={'name':p.name,'sha256':digest(p),'modules':[]}
            for mod, syms in groups.items():
                d=modules.get(mod,{});exports={x['name']:x for x in d.get('exports',[]) if x.get('name')}
                checks=[]
                for sym in syms:
                    entry=exports.get(sym);forward=entry.get('forwarder') if entry else None
                    ok=entry is not None
                    if forward:
                        library,fn=forward.rsplit('.',1)
                        choices=[library.lower(),library.lower()+'.exe',library.lower()+'.dll',library.lower()+'.sys']
                        ok=any(any(x.get('name')==fn and not x.get('forwarder') for x in modules.get(c,{}).get('exports',[])) for c in choices)
                    checks.append({'symbol':sym,'resolved':ok,'forwarder':forward})
                result['modules'].append({'module':mod,'version':d.get('version_resource',{}).get('FileVersion'),'sha256':d.get('hashes',{}).get('sha256'),'checks':checks})
            report['drivers'].append(result)
    return report

if __name__=='__main__':
    result=check(*sys.argv[1:]);print(json.dumps(result,indent=2));
    assert all(c['resolved'] for d in result['drivers'] for m in d['modules'] for c in m['checks'])
