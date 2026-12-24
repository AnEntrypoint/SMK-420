import runpy, subprocess, sys

sys.path.insert(0, 'tests')
plain = subprocess.run


def timed(command, **more):
    try:
        return plain(command, **{'timeout': 300, **more})
    except subprocess.TimeoutExpired as late:
        return subprocess.CompletedProcess(command, 124, (late.stdout or b'').decode() if isinstance(late.stdout, bytes) else late.stdout or '', 'never ends')


subprocess.run = timed
runpy.run_path('tests/ble_tests.py', run_name='__main__')
