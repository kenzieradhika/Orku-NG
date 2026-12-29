"""SQLite relation tests and negative integration tests with the actual client drivers."""
from pathlib import Path
import json
import socket
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
cli = root / 'orku'


def invoke(command, source, expected=0, env=None):
    (work / 'test.ork').write_text(source)
    p = subprocess.run([cli, command, 'test.ork'], cwd=work, capture_output=True, text=True,
                       env=env or {}, timeout=12)
    assert p.returncode == expected, (p.returncode, p.stderr)
    return p


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    program = (root / 'examples/relations.ork').read_text()
    invoke('check', program)
    assert not (work / 'relasi-demo.db').exists()
    for _ in range(2):
        results = list(map(json.loads, invoke('run', program).stdout.splitlines()))
        assert results == [
            [{'id': 1, 'kategori_id': 1, 'nama': 'Wedang'}, {'id': 2, 'kategori_id': 1, 'nama': 'Kopi'}],
            {'id': 1, 'nama': 'Minuman'},
            [{'id': 1, 'nama': 'Hangat'}, {'id': 2, 'nama': 'Lokal'}]]
    extra = '''
out json.encode(sqlite.belongsTo(db, "kategori", "kategori_id", model, kategori))
kategori.id = 99
out json.encode(sqlite.hasMany(db, "menu", "kategori_id", kategori, model))
out json.encode(sqlite.manyToMany(db, "label", "menu_label", "menu_id", "label_id", daftar[1], kategori))
'''
    assert invoke('run', program+extra).stdout.endswith('null\n[]\n[{"id":2,"nama":"Lokal"}]\n')
    assert 'R311' in invoke('run', program.replace('"menu_label",', '"invalid.table",'), 1).stderr
    assert 'R311' in invoke('run', program.replace('"kategori_id", kategori, model', '"missing", kategori, model'), 1).stderr
    assert 'E200' in invoke('check', program.replace('"kategori_id", kategori, model', '"kategori_id", 2, model'), 2).stderr

    # Reserve an unused loopback port without listening. No external database
    # or workstation credentials are accessed by these connection tests.
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        config = dict(TEST_DATABASE='empty', TEST_USER='demo', TEST_PASSWORD='test-value-only',
                      TEST_PORT=str(reserved.getsockname()[1]))
        for driver, expected in [('postgres', 'PostgreSQL'), ('mysql', 'MySQL')]:
            example = (root / 'examples' / (driver + '.ork')).read_text()
            invoke('check', example)
            invoke('build', example)
            assert 'R315' in invoke('run', example, 1).stderr
            for op in ['exec', 'query']:
                source = f'use {driver}\nout {driver}.{op}("TEST", "SELECT 1")'
                err = invoke('run', source, 1, config).stderr
                assert 'test-value-only' not in err
                assert f'Koneksi {expected} gagal' in err or 'Driver tidak tersedia' in err, err
                if 'Driver tidak tersedia' in err:
                    print('Driver not installed:', driver)
                bad = invoke('run', source, 1, {**config, 'TEST_PORT': '0'}).stderr
                assert 'Port database' in bad
            assert 'E200' in invoke('check', f'use {driver}\nout {driver}.query("A","SQL",true)', 2).stderr
            assert 'E101' in invoke('check', f'use {driver}\nout {driver}.missing()', 2).stderr
            # Repeated failures close connections but must not acquire a
            # new dynamic-loader reference for each call. Linux/glibc only.
            repeat = f'''use {driver}
5 times {{
    try {{ out {driver}.query("TEST", "SELECT 1") }} catch e {{ out e }}
}}'''
            invoke('build', repeat)
            proc = subprocess.run([work/'test'], cwd=work, env={**config, 'LD_DEBUG': 'files'},
                                  capture_output=True, text=True, timeout=12, check=True)
            assert proc.stdout.count('R315') == 5, proc.stdout
            lib = 'libpq.so.5' if driver == 'postgres' else 'libmariadb.so.3'
            opens = [line for line in proc.stderr.splitlines()
                     if lib in line and 'direct_opencount=' in line]
            assert len(opens) <= 1, opens
print('SQLite associations, static contracts, profile validation and driver error handling passed')
