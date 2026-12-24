"""Browser integration test with mock HTTP backend (requires Chromium + Playwright)."""
from pathlib import Path
from playwright.sync_api import sync_playwright, expect

html = (Path(__file__).resolve().parents[1] / 'Terminal_preview.html').read_text()
mock = r"""<script>
window.mockSlots = {};
window.mockCwd="/home";
window.fetch = async (url, opts) => {
  const resp = (body,status=200) => new Response(body,{status});
  if(opts.headers['X-Nexus-Key'] !== '9630') return resp('Clave incorrecta',403);
  let c=opts.body;
  if(c.startsWith('net set '))return resp('Enter router password in the masked prompt.');
  if(c.startsWith('net password\n'))return resp('WiFi saved.');
  if(c==='info') return resp('NEXUS-96 v0.6 / RA4M1\nAP: READY');
  if(c==='pwd') return resp(mockCwd);
  if(c==='cd /usr/apps'){mockCwd='/usr/apps';return resp(mockCwd)}
  if(c==='help') return resp('help, info, uname, uptime, free, pwd');
  if(c.startsWith('cat ')){let slot=c.split(' ')[1];return slot in mockSlots?resp(mockSlots[slot]):resp('ERROR slot empty or corrupt',404)}
  if(c.startsWith('save ')){let n=c.indexOf('\n');mockSlots[c.slice(0,n).split(' ')[1]]=c.slice(n+1);return resp('SAVED AND VERIFIED')}
  if(c==='run\nINPUT x\nPRINT\nHALT')return resp('INPUT x: type input <integer> (or cancel)');
  if(c==='input 14')return resp('A = 14\nHALT OK');
  if(c.startsWith('run\n'))return resp('A = 12\nHALT OK');
  return resp(c);
};
</script>"""

with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path='/usr/bin/chromium', args=['--no-sandbox'])
    page = browser.new_page(viewport={'width': 390, 'height': 844})
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.set_content(html.replace('<script>',mock+'<script>',1))
    field = page.locator('#input')
    log = page.locator('#log')
    def enter(s):
        expect(field).to_be_enabled(); field.fill(s); field.press('Enter'); expect(field).to_be_enabled()
    expect(field).to_have_attribute('type', 'password')
    enter('wrong'); expect(log).to_contain_text('Clave incorrecta')
    enter('9630'); expect(field).to_have_attribute('type', 'text'); expect(log).to_contain_text('Acceso concedido')
    assert '9630' not in log.inner_text()
    enter('net set Lab'); expect(field).to_have_attribute('type','password'); enter('ExampleOnly123'); expect(field).to_have_attribute('type','text'); expect(log).to_contain_text('WiFi saved.'); assert 'ExampleOnly123' not in log.inner_text();
    enter('help'); expect(log).to_contain_text('uname, uptime, free')
    field.press('ArrowUp'); expect(field).to_have_value('help')
    enter('edit 0'); expect(page.locator('#state')).to_have_text('EDIT / RAM')
    for line in ['SET 7', 'ADD 5', 'PRINT', 'HALT']: enter(line)
    enter('.show'); expect(log).to_contain_text('02 ADD 5')
    enter('.save'); expect(log).to_contain_text('SAVED AND VERIFIED')
    assert page.evaluate("mockSlots['0']") == 'SET 7\nADD 5\nPRINT\nHALT'
    enter('.run'); expect(log).to_contain_text('A = 12')
    enter('.exit'); expect(page.locator('#state')).to_have_text('LOCAL / READY')
    enter('echo <img src=x onerror=alert(1)>'); expect(log).to_contain_text('<img src=x onerror=alert(1)>')
    assert log.locator('img').count() == 0
    enter('cd /usr/apps'); expect(page.locator('#prompt')).to_have_text('nexus@r4:/usr/apps$')
    enter('nano /home/demo.nx'); enter('SET 12'); enter('HALT'); enter('.save'); enter('.exit'); assert page.evaluate("mockSlots['/home/demo.nx']") == 'SET 12\nHALT'
    enter('nano /home/input.nx'); enter('INPUT x'); enter('PRINT'); enter('HALT'); enter('.run'); expect(log).to_contain_text('INPUT x: type input'); enter('.input 14'); expect(log).to_contain_text('A = 14'); enter('.exit'); enter('clear'); expect(log).to_be_empty()
    enter('history'); expect(log).to_contain_text('edit 0')
    enter('logout'); expect(field).to_have_attribute('type','password'); expect(log).not_to_contain_text('SET 7')
    assert not errors, errors
    browser.close()
    print('PASS browser: login, auth failure, password masking, command history, editor, save, run, input routing, escaping, clear, logout (mock API, Chromium).')
