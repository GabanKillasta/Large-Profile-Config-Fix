"""Exercise the real native guard across DLL paths, threads and processes."""
from concurrent.futures import ThreadPoolExecutor
import ctypes
import json
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parent
test = root / 'build/ProfileConfigFix-Test.dll'

def run(case):
    copies = []
    for number in range(5):
        path = root / f'build/guard-{case}-{number}/ProfileConfigFix.dll'
        path.parent.mkdir(exist_ok=True)
        shutil.copy2(test, path)
        dll = ctypes.CDLL(str(path))
        dll.ProfileFixTestClaim.restype = ctypes.c_int
        copies.append(dll)
    if case == 'single':
        assert copies[0].ProfileFixTestClaim() == 1
        assert copies[0].ProfileFixTestClaim() == 0
        assert all(dll.ProfileFixTestClaim() == 0 for dll in copies[1:])
    elif case == 'concurrent':
        with ThreadPoolExecutor(max_workers=20) as pool:
            results = list(pool.map(lambda i: copies[i % 5].ProfileFixTestClaim(), range(20)))
        assert sum(results) == 1, results
    elif case == 'retry':
        assert copies[0].ProfileFixTestClaim() == 1
        assert copies[1].ProfileFixTestClaim() == 0
        copies[0].ProfileFixTestRelease()
        assert copies[1].ProfileFixTestClaim() == 1
    elif case == 'unsupported':
        copies[0].ProfileFixTestRejectEngine()
        assert copies[1].ProfileFixTestClaim() == 1
    elif case == 'process':
        assert copies[0].ProfileFixTestClaim() == 1
        child = subprocess.run([sys.executable, __file__, 'child'], check=True, capture_output=True, text=True)
        assert 'separate process owns its own claim' in child.stdout
    elif case == 'child':
        assert copies[0].ProfileFixTestClaim() == 1
        print('separate process owns its own claim')
    print(case + ' passed')

if len(sys.argv) > 1:
    run(sys.argv[1])
else:
    for case in ('single', 'concurrent', 'retry', 'unsupported', 'process'):
        subprocess.run([sys.executable, __file__, case], check=True)
    production = ctypes.CDLL(str(root / 'build/ProfileConfigFix.dll'))
    assert not hasattr(production, 'ProfileFixTestClaim'), 'Test exports must not ship'
    report = {'isolated_native_guard_scenarios': 5, 'duplicate_dll_copies': 5,
              'concurrent_claim_attempts': 20, 'test_exports_absent_from_production': True}
    (root / 'bundle-validation.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))
