"""Use the portable compiler for all stages after the initial bootstrap."""
from wasm import ROOT, Path, TemporaryDirectory, w, engine, invoke, cases, check

seed = (ROOT/'build/orku.wasm').read_bytes()
cc = w.Module(engine, seed)
with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    for name in ['compiler.ork', 'runtime.ork']:
        (folder/name).write_bytes((ROOT/'build'/name).read_bytes())
    for i in [2,3]:
        dest = f'gen{i}.wasm'
        result = invoke(cc,folder,['bootstrap','compiler.ork','runtime.ork',dest])
        assert result == (0,b'',b''), result
        data = (folder/dest).read_bytes()
        assert data == seed
        cc = w.Module(engine, data)
print('Portable compiler fixed point passed')
for case in cases:
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder/'main.ork').write_bytes(case['source'].encode())
        for key, data in case.get('files', {}).items():
            (folder/key).write_bytes(data.encode())
        for cmd in ['check','run']:
            result = invoke(cc, folder, [cmd,'main.ork'],case['stdin'])
            status,out,err = result
            diag = (case['diagnostic'] or '').encode()
            expected = (case['status'],case['stdout'].encode(),diag)
            if cmd=='check' and not diag.startswith(b'E'):
                expected = (0,b'',b'')
            assert (status,out,err[:4]) == expected, (cmd,case['id'],result)
    check(case,cc)
print(len(cases),'portable check/run/build cases passed')
