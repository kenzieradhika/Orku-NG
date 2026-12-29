"""Use the portable compiler for all stages after the initial bootstrap."""
from diagnostics import verify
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

with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    compiler = (ROOT/'build/compiler.ork').read_bytes()
    runtime = (ROOT/'build/runtime.ork').read_bytes()
    (folder/'runtime.ork').write_bytes(runtime)
    (folder/'compiler.ork').write_bytes(compiler.replace(b'alpha.11-native',b'bootstrap-probe'))
    assert invoke(cc,folder,['bootstrap','compiler.ork','runtime.ork','changed.wasm']) == (0,b'',b'')
    changed = w.Module.from_file(engine,folder/'changed.wasm')
    assert b'bootstrap-probe' in invoke(changed,folder,['--version'])[1]
    (folder/'compiler.ork').write_bytes(compiler)
    assert invoke(changed,folder,['bootstrap','compiler.ork','runtime.ork','restored.wasm']) == (0,b'',b'')
    assert (folder/'restored.wasm').read_bytes()==seed
    for target,name in [('arm64','orku-arm64'),('windows-x64','orku.exe'),('macos-x64','orku-macos-x64'),
                        ('macos-arm64','orku-macos-arm64'),('android-x64','orku-android-x64')]:
        result = invoke(cc,folder,['bootstrap','compiler.ork','runtime.ork',name,'--target',target])
        assert result == (0,b'',b''), (target,result)
        assert (folder/name).read_bytes()==(ROOT/'build'/name).read_bytes(),target
    assert invoke(cc,folder,['repl'],'dua(n: Int): Int -> n * 2\nnama := ["Ayu",\n"Rio"]\n:cancel\ntiga(n: Int): Int -> n * 3\nnama\ndua(tiga(4))\n:reset\ndua(n: Int): Int -> n + 1\ndua(3)') == (0,b'["Ayu", "Rio"]\n24\n4\n',b'')
    assert invoke(cc,folder,['repl'],'a := 4\na * 3\n:vars\n') == (0,b'12\na : Int = 4\n',b'')
    (folder/'data').write_text('private')
    (folder/'main.ork').write_text('use file\nx := file.read("data") else { stop 1 }\nout x')
    assert invoke(cc,folder,['build','--target','wasm','main.ork']) == (0,b'',b'')
    reader = w.Module.from_file(engine,folder/'main.wasm')
    assert invoke(reader,folder,allow=False) == (1,b'',b'')
    assert invoke(reader,folder) == (0,b'private\n',b'')
    (folder/'main.ork').write_text('use "a.ork"\nout twice(9)')
    (folder/'a.ork').write_text('twice(x: Int): Int -> x*2')
    assert invoke(cc,folder,['run','main.ork']) == (0,b'18\n',b'')
    (folder/'a.ork').write_text('use "main.ork"')
    assert invoke(cc,folder,['check','main.ork'])[2].startswith(b'E105')
print('Mutation, restoration, cross-target compiler parity, REPL, WASI file access and imports passed')

with TemporaryDirectory() as tmp:
    verify(lambda args: invoke(cc,Path(tmp),args), Path(tmp))
print('WASI diagnostic parity passed')
