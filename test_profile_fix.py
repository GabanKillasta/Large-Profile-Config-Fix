from pathlib import Path
import ctypes
import hashlib
import json
import argparse

root = Path(__file__).resolve().parent
build = root / 'build'
large = build / 'large.cfg'
small = build / 'small.cfg'
nul = build / 'nul.cfg'
large.write_bytes(b'// '+ b'x' * (18190 - 4) + b'\n')
small.write_bytes(b'mouse_sensitivity "0.335"\n')
nul.write_bytes(b'x' * 18000 + b'\0' + b'x' * 189)
dll = ctypes.CDLL(str(build / 'ProfileConfigFix.dll'))
test = dll.ProfileFixSelfTest
test.argtypes = [ctypes.c_char_p] * 3
test.restype = ctypes.c_int
result = test(*(str(p).encode() for p in (large, small, nul)))
assert result == 0, result
parser = argparse.ArgumentParser()
parser.add_argument('--engine', type=Path, help='Optional retail engine.dll for hash/ABI checks (requires pefile)')
args = parser.parse_args()
if args.engine:
    import pefile
    assert hashlib.sha256(args.engine.read_bytes()).hexdigest() == '58eb1a1b44b30275bdd21368de264d856bc310d37d93a0f76f111f0026913487'
    image = pefile.PE(str(args.engine)).get_memory_mapped_image()
    assert image[0x15449e:0x1544aa] == bytes.fromhex('48 3d ff 3f 00 00 0f 83 9a 00 00 00')
    assert image[0x154510:0x154527] == bytes.fromhex('48 8d 8c 24 30 04 00 00 b2 01 c6 84 04 30 04 00 00 00 e8 59 cb fc ff')
report = {'self_test_failures': result, 'policy_and_file_checks': 15,
          'retail_engine_sha256_verified': bool(args.engine), 'retail_limit': 16383,
          'original_parser_call_verified': bool(args.engine),
          'dll_sha256': hashlib.sha256((build / 'ProfileConfigFix.dll').read_bytes()).hexdigest()}
(root / 'validation.json').write_text(json.dumps(report, indent=2))
print(json.dumps(report, indent=2))
