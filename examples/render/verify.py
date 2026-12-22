import subprocess, sys, urllib.request, urllib.error
p = subprocess.Popen([sys.argv[1]],stdout=subprocess.PIPE)
try:
    assert p.stdout.readline().strip()==b'ready'
    def request(path,body=None,secret='a'*32):
        req=urllib.request.Request('http://127.0.0.1:19891/'+path,data=body,headers={'X-Telegram-Bot-Api-Secret-Token':secret,'Content-Type':'application/json'})
        try:
            with urllib.request.urlopen(req,timeout=3) as res: return res.status
        except urllib.error.HTTPError as err: return err.code
    assert request('healthz')==200
    with urllib.request.urlopen('http://127.0.0.1:19891/',timeout=3) as res:
        assert res.read()==b'Bot is running'
    body=b'{"update_id":123,"message":{"text":"/ping"}}'
    assert request('telegram',body,'b'*32)==403
    assert request('telegram',b'{')==400
    assert request('telegram',body)==200
    assert request('telegram',body)==200
    assert p.wait(timeout=5)==0
    print('Local health, secret, invalid JSON, update delivery and deduplication passed')
finally:
    if p.poll() is None: p.kill()
