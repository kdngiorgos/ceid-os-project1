from pathlib import Path
import pexpect, subprocess, os, glob, tempfile, hashlib
root=Path(__file__).parent.resolve(); cwd=root/'1_shell'; ev=root/'evidence'
# Fault injection: mock only mktemp to verify explicit handling of creation error.
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'mktemp';p.write_text('#!/bin/sh\nexit 1\n');p.chmod(0o755)
    r=subprocess.run(['bash','books.sh'],cwd=cwd,env={**os.environ,'PATH':d+':'+os.environ['PATH']},capture_output=True,text=True)
    assert r.returncode==1 and 'αποτυχία δημιουργίας' in r.stderr
    (ev/'24_mktemp_fault.txt').write_text(r.stdout+r.stderr+f'Κωδικός εξόδου: {r.returncode}\n')
# Fault injection: remove write permission on the staging file after valid load.
old=set(glob.glob('/tmp/books_catalog.*')+glob.glob('/tmp/books_tmp.*'))
c=pexpect.spawn('bash',['books.sh'],cwd=str(cwd),encoding='utf-8',timeout=5)
c.expect_exact('Επιλογή: ');c.sendline('1');c.expect_exact('Διαδρομή αρχείου [books.csv]: ');c.sendline('');c.expect_exact('Επιλογή: ')
new=set(glob.glob('/tmp/books_catalog.*')+glob.glob('/tmp/books_tmp.*'))-old
staged=next(x for x in new if 'books_catalog.' in x)
os.chmod(staged,0o400)
c.sendline('3');c.expect_exact('ISBN: ');c.sendline('978-1-0000-0001-6');c.expect_exact('Πεδίο (αριθμός ή όνομα): ');c.sendline('7');c.expect_exact('Νέα τιμή: ');c.sendline('1.00');c.expect_exact('Επιλογή: ')
response=c.before.split('==========')[0].strip()
assert 'αποτυχία εγγραφής' in response
c.sendline('2');c.expect_exact('ISBN: ');c.sendline('978-1-0000-0001-6');c.expect_exact('Επιλογή: ')
search=c.before.split('==========')[0].strip()
assert '47.06' in search and '1.00' not in search
c.sendline('6');c.expect(pexpect.EOF);c.close()
assert not any(Path(x).exists() for x in new)
(ev/'25_write_fault.txt').write_text(response+'\n\n'+search+'\n')
print('PASS: injected mktemp failure; injected staging write failure; original record preserved; temporary files cleaned')
