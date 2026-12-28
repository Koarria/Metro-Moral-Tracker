import json
import threading
import time
import unittest
from urllib.error import HTTPError
from urllib.request import urlopen, Request
from unittest.mock import patch

from chapters import CHAPTERS
from moral_tasks import chapter_tasks
from steam_overlay import OverlayStore, OverlayServer, live_snapshot, HOST, MAX_SAMPLE_AGE


def message(chapter, records=()):
    return {'kind': 'sample', 'records': list(records),
            'level': {'chapter_id': chapter, 'reason': None}}


class OverlayTests(unittest.TestCase):
    def test_live_zero_and_signed_total(self):
        data = live_snapshot([], {'chapter_id': 'l00_1'})
        self.assertEqual((data['score'], data['chapter'], data['positive'], data['negative']), (0,'Sparta',0,0))
        data = live_snapshot([{'comment':'karma_l00_1_guitar_use','points':1},
                              {'comment':'other','points':-2}], {'chapter_id':'l00_1'})
        self.assertEqual((data['score'],data['positive'],data['negative']),(-1,1,2))
        self.assertEqual(data['forecast']['status'],'unknown')
        self.assertTrue(any(t['status']=='done' and 'Gitarre' in t['hint'] for t in data['tasks']))

    def test_all_chapters_have_exact_current_tasks(self):
        for chapter in CHAPTERS:
            data = live_snapshot([], {'chapter_id':chapter})
            self.assertEqual(data['chapter'],CHAPTERS[chapter])
            self.assertEqual(len(data['tasks']),len(chapter_tasks([],chapter)))
            self.assertEqual([t['hint'] for t in data['tasks']],
                             [t['hint'] for t in chapter_tasks([],chapter)])
            self.assertNotIn('pid',data)
            self.assertNotIn('path',data)

    def test_threshold_uses_same_signed_sum(self):
        data=live_snapshot([{'points':110,'comment':'other'}],{'chapter_id':'l20'})
        self.assertEqual(data['score'],110)
        self.assertIn('Schwelle erreicht',data['ending'])
        self.assertEqual(data['threshold'],110)

    def test_transition_and_rollback_clear_old_tasks(self):
        store=OverlayStore()
        store.publish(message('l00_1',[{'comment':'karma_l00_1_guitar_use','points':1}]))
        self.assertTrue(any(t['status']=='done' for t in store.snapshot()['tasks']))
        store.publish({'kind':'unavailable','message':'Levelwechsel'})
        self.assertEqual(store.snapshot()['tasks'],[])
        self.assertIsNone(store.snapshot()['score'])
        store.publish(message('l00_2'))
        self.assertEqual(store.snapshot()['chapter_id'],'l00_2')
        self.assertEqual(store.snapshot()['score'],0)
        self.assertFalse(any('Gitarre' in t['hint'] for t in store.snapshot()['tasks']))
        store.publish(message('l00_1'))
        self.assertFalse(any(t['status']=='done' for t in store.snapshot()['tasks']))
        store.publish({'kind':'attached','pid':999,'base':'0x0000'})
        self.assertFalse(store.snapshot()['available'])
        self.assertNotIn('pid',store.snapshot())

    def test_unknown_level_no_spoilers(self):
        data=live_snapshot([],{'chapter_id':'unknown','reason':'Codeprüfung fehlgeschlagen'})
        self.assertTrue(data['available'])
        self.assertIsNone(data['chapter_id'])
        self.assertEqual(data['tasks'],[])
        self.assertIsNone(data['chapter_points'])

    def test_stale_data_is_never_displayed(self):
        store=OverlayStore()
        with patch('steam_overlay.time.monotonic',return_value=10):
            store.publish(message('l00_1'))
        with patch('steam_overlay.time.monotonic',return_value=10+MAX_SAMPLE_AGE+1):
            data=store.snapshot()
            self.assertFalse(data['available'])
            self.assertEqual(data['tasks'],[])


class HttpTests(unittest.TestCase):
    def setUp(self):
        self.store=OverlayStore()
        self.server=OverlayServer(self.store,port=0)
        self.thread=threading.Thread(target=self.server.serve_forever,kwargs={'poll_interval':.05},daemon=True)
        self.thread.start()
        self.base=f'http://{HOST}:{self.server.server_port}'

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join(timeout=2)

    def test_local_binding_and_resources(self):
        self.assertEqual(self.server.server_address[0],HOST)
        for path,marker in (('/',b'MORALPUNKTE'),('/overlay.css',b'.summary'),('/overlay.js',b'SpoilerVisibility')):
            with urlopen(self.base+path,timeout=3) as r:
                self.assertEqual(r.status,200)
                self.assertIn(marker,r.read())
                self.assertEqual(r.headers['Cache-Control'],'no-store')
                self.assertIn("connect-src 'self'",r.headers['Content-Security-Policy'])
                self.assertIsNone(r.headers.get('Access-Control-Allow-Origin'))

    def test_live_endpoint_and_reset(self):
        with urlopen(self.base+'/state',timeout=3) as r:
            self.assertFalse(json.load(r)['available'])
        self.store.publish(message('l00_1',[{'comment':'karma_l00_1_guitar_use','points':1}]))
        with urlopen(self.base+'/state',timeout=3) as r:
            result=json.load(r)
        self.assertEqual(result['score'],1)
        self.assertTrue(any(t['status']=='done' for t in result['tasks']))
        self.store.publish({'kind':'unavailable','message':'Spiel beendet'})
        with urlopen(self.base+'/state',timeout=3) as r:
            self.assertEqual(json.load(r)['tasks'],[])

    def test_host_check_and_no_directory_serving(self):
        with self.assertRaises(HTTPError) as err:
            urlopen(Request(self.base+'/state',headers={'Host':'external.invalid'}),timeout=3)
        self.assertEqual(err.exception.code,403)
        for path in ('/VERSION','/../chapter_catalog.json','/moral_hints.json'):
            with self.assertRaises(HTTPError) as err:
                urlopen(self.base+path,timeout=3)
            self.assertEqual(err.exception.code,404)
        with self.assertRaises(HTTPError) as err:
            urlopen(Request(self.base+'/state',data=b'{}',method='POST'),timeout=3)
        self.assertEqual(err.exception.code,501)


if __name__=='__main__':unittest.main()
