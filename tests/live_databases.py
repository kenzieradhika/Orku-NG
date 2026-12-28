"""Opt-in checks against disposable local database servers. Nothing is run on import."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]


def verify(driver):
    prefix = 'ORKU_PG' if driver == 'postgres' else 'ORKU_MY'
    sql = ('SELECT $1::text AS nama, $2::text AS kota, NULL::text AS kosong' if driver == 'postgres'
           else 'SELECT ? AS nama, ? AS kota, NULL AS kosong')
    source = f'''use {driver}
out {driver}.query("{prefix}", "{sql}", ["Es 'Kopi' 🙂", "Magelang"])
out {driver}.exec("{prefix}", "CREATE TEMPORARY TABLE orku_smoke (id INTEGER)")
'''
    with tempfile.TemporaryDirectory() as tmp:
        Path(tmp, 'remote.ork').write_text(source)
        p = subprocess.run([root / 'orku', 'run', 'remote.ork'], cwd=tmp, capture_output=True,
                           text=True, timeout=20)
        assert p.returncode == 0, p.stderr
        records, changes = p.stdout.splitlines()
        assert json.loads(records) == [{'nama': "Es 'Kopi' 🙂", 'kota': 'Magelang', 'kosong': None}]
        assert changes == '0'
    print(driver, 'live SELECT with parameters and temporary table passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('driver', choices=('postgres', 'mysql', 'both'))
    arg = parser.parse_args()
    for driver in ['postgres', 'mysql'] if arg.driver == 'both' else [arg.driver]:
        verify(driver)
