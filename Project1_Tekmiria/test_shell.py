from pathlib import Path
import pexpect, os, re, glob, csv, hashlib, subprocess, time, io
root=Path(__file__).resolve().parent
cwd=root/'1_shell'; ev=root/'evidence'; ev.mkdir(exist_ok=True)
original=(cwd/'books.csv').read_bytes()
for p in ['test_saved.csv','bad.csv','duplicate.csv','bad_isbn.csv']:
    (cwd/p).unlink(missing_ok=True)
first=original.decode().splitlines()[0]
(cwd/'duplicate.csv').write_text(first+'\n'+first.replace('978-1-0000-0001-6','9781000000016')+'\n')
(cwd/'bad.csv').write_text('123;invalid\n')
(cwd/'bad_isbn.csv').write_text('abc;Title;Author;2020;Science;Available;4.50\n')
before=set(glob.glob('/tmp/books_catalog.*')+glob.glob('/tmp/books_tmp.*'))
log=open(ev/'shell_full.log','w')
env=os.environ.copy();env.update(TERM='xterm',LC_ALL='C.UTF-8',LESS='-X')
c=pexpect.spawn('bash',['books.sh'],cwd=str(cwd),env=env,encoding='utf-8',dimensions=(17,160),timeout=10)
c.logfile=log
menu='Επιλογή: '
assertions=[]
def snap(name,data):
    (ev/(name+'.txt')).write_text(data)
def expect(p):
    c.expect_exact(p)
    return c.before+c.after
def start():
    return expect(menu)
def step(s, p):
    c.sendline(s)
    return expect(p)
def check(label,txt,needle):
    assert needle in txt, (label,txt,needle)
    assertions.append(label)
def segment(name,txt):
    # Keep actual prompt, input and response; menu following response is redundant.
    txt=txt.split('========== Κατάλογος Βιβλίων ==========',1)[0].rstrip()
    snap(name,txt)
init=start()
s='Επιλογή: '+step('1','Διαδρομή αρχείου [books.csv]: ')+step('',menu)
check('default load',s,'Φορτώθηκαν 1000 εγγραφές')
snap('01_load',init+s[len(menu):].split('========== Κατάλογος Βιβλίων ==========',1)[0].rstrip())
def load(path):
    return menu+step('1','Διαδρομή αρχείου [books.csv]: ')+step(path,menu)
s=load('missing.csv');check('missing file',s,'δεν υπάρχει');segment('02_missing',s)
s=load('duplicate.csv');check('normalized duplicate',s,'διπλότυπα ISBN');segment('03_duplicate',s)
s=load('bad.csv');check('bad fields',s,'δεν έχει τη μορφή');segment('04_bad',s)
s=load('bad_isbn.csv');check('malformed ISBN file',s,'δεν έχει τη μορφή');segment('05_bad_isbn',s)
def search(isbn):
    return menu+step('2','ISBN: ')+step(isbn,menu)
s=search('978-1-0000-0003-0');check('found',s,'Secret Horizon: Collected Essays');segment('06_search',s)
s=search('97810000000030'); # invalid length, separate valid numeric below
s=search('9781000000030');check('search without hyphens',s,'Secret Horizon');segment('07_normalized',s)
s=search('978-1-0000-9999-9');check('missing ISBN',s,'Δεν βρέθηκε');segment('08_notfound',s)
s=search('abc');check('invalid ISBN',s,'μη έγκυρο ISBN');segment('09_invalid',s)
def update(field,value=None,isbn='978-1-0000-0003-0'):
    s=menu+step('3','ISBN: ')+step(isbn,'Πεδίο (αριθμός ή όνομα): ')
    if value is None: return s+step(field,menu)
    return s+step(field,'Νέα τιμή: ')+step(value,menu)
s=update('7','24.90');check('update numeric',s,'Νέα τιμή:    24.90');segment('10_update_price',s)
s=update('τίτλος',r'Tom & Jerry | A\B');check('update name, escaped characters',s,r'Νέα τιμή:    Tom & Jerry | A\B');segment('11_update_title',s)
for label,field,value,needle,name in [
 ('immutable ISBN','1',None,'δεν τροποποιείται','12_forbidden'),
 ('field range','9',None,'μη έγκυρη επιλογή πεδίου','13_out_of_range'),
 ('delimiter','2','Wrong;Title',"δεν επιτρέπεται",'14_delimiter'),
 ('price validation','7','abc','αριθμός','15_price_error')]:
    s=update(field,value);check(label,s,needle);segment(name,s)
s=search('978-1-0000-0003-0');check('persisted special characters',s,r'Tom & Jerry | A\B');check('persisted price',s,'24.90');segment('16_search_updated',s)

# Real interactive less: page 1, Space, page 2, q.
c.sendline('4')
c.expect_exact('\r\n:\x1b[K')
# less status prompt is colon when TERM=xterm. Record raw terminal bytes for verification.
p1=c.before+c.after
snap('17_page1_raw',p1)
c.send(' ')
c.expect_exact('\r\n:\x1b[K')
p2=c.before+c.after
snap('18_page2_raw',p2)
c.send('q')
exitpager=expect(menu)
assert 'Broken pipe' not in exitpager
assert 'Crimson Horizon' in p1,repr(p1)
assert 'Crimson Horizon' not in p2,repr(p2)
assert re.search(r'16 +978-',p2),repr(p2)
assert re.search(r'(?m)^31 +978-',p2),repr(p2)
assert re.search(r'(?m)^15 +978-',p1),repr(p1)
assertions.append('Space advances to different page in real less')

def save(path,answer=None):
    s=menu+step('5','Διαδρομή αρχείου αποθήκευσης [books.csv]: ')
    if answer is None:return s+step(path,menu)
    return s+step(path,'Αντικατάσταση; (y/n): ')+step(answer,menu)
s=save('test_saved.csv');check('save new',s,'1000 εγγραφές');segment('19_save',s)
data=(cwd/'test_saved.csv').read_bytes();rows=list(csv.reader(io.StringIO(data.decode()),delimiter=';'))
origrows=list(csv.reader(io.StringIO(original.decode()),delimiter=';'))
assert len(rows)==len(origrows)==1000
assert rows[2][1]==r'Tom & Jerry | A\B' and rows[2][6]=='24.90'
assert rows[:2]==origrows[:2] and rows[3:]==origrows[3:]
assert rows[2][0]==origrows[2][0] and rows[2][2:6]==origrows[2][2:6]
assertions.append('saved file verified: exactly 2 fields changed, 1000 rows')
s=save('test_saved.csv','n');check('decline overwrite',s,'ακυρώθηκε');segment('20_cancel',s)
assert (cwd/'test_saved.csv').read_bytes()==data
s=save('test_saved.csv','y');check('accept overwrite',s,'1000 εγγραφές');segment('21_overwrite',s)
s=save('missing_dir/output.csv');check('save failure',s,'αποτυχία εγγραφής');segment('22_save_error',s)
c.sendline('6'); c.expect(pexpect.EOF); snap('23_exit',menu+c.before);c.close();log.close()
assert c.exitstatus==0
after=set(glob.glob('/tmp/books_catalog.*')+glob.glob('/tmp/books_tmp.*'))
assert after==before,(before,after)
assert (cwd/'books.csv').read_bytes()==original
assertions+=['exit status 0','temporary files cleaned','original CSV unchanged']
(ev/'shell_checks.txt').write_text('\n'.join('PASS: '+a for a in assertions)+'\n')
print((ev/'shell_checks.txt').read_text())
