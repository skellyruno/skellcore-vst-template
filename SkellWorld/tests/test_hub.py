#!/usr/bin/env python3
import importlib.util
import socket
import threading
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location("skellworld_hub",ROOT / "tools" / "skellworld_hub.py")
hub=importlib.util.module_from_spec(spec)
spec.loader.exec_module(hub)

class WorldHubTests(unittest.TestCase):
    def setUp(self):
        self.server=hub.WorldServer(("127.0.0.1",0))
        self.thread=threading.Thread(target=self.server.serve_forever,daemon=True)
        self.thread.start()
        self.clients=[]
    def tearDown(self):
        for sock,file in self.clients:
            file.close()
            sock.close()
        self.server.shutdown()
        self.server.server_close()
        self.thread.join(timeout=3)
    def peer(self,instance,product):
        sock=socket.create_connection(self.server.server_address,timeout=3)
        sock.settimeout(3)
        file=sock.makefile("rb")
        self.clients.append((sock,file))
        sock.sendall(hub.encode("HELLO",instance,product,product))
        self.assertEqual(hub.decode(file.readline(256))[0],"WELCOME")
        return sock,file
    def test_protocol_and_roundtrip(self):
        a,af=self.peer("one","skell.eq")
        b,bf=self.peer("two","skell.tune")
        self.assertEqual(hub.decode(bf.readline(256)),["PEER","one","skell.eq","online"])
        self.assertEqual(hub.decode(af.readline(256)),["PEER","two","skell.tune","online"])
        a.sendall(hub.encode("EVENT","one","theme","neon"))
        self.assertEqual(hub.decode(bf.readline(256)),["EVENT","one","theme","neon"])
        a.sendall(hub.encode("BYE","one","skell.eq","offline"))
        self.assertEqual(hub.decode(bf.readline(256)),["PEER","one","skell.eq","offline"])
    def test_concurrent_joins_single_announcement(self):
        count=12
        barrier=threading.Barrier(count)
        def join(i):
            barrier.wait(timeout=5)
            return self.peer(f"join-{i}", "skell.eq")
        with ThreadPoolExecutor(max_workers=count) as executor:
            peers=list(executor.map(join,range(count)))
        for i,(_,file) in enumerate(peers):
            expected={f"join-{j}" for j in range(count) if j!=i}
            frames=[hub.decode(file.readline(256)) for _ in range(count-1)]
            self.assertTrue(all(f and f[0]=="PEER" and f[3]=="online" for f in frames))
            self.assertEqual({f[1] for f in frames},expected)
        peers[0][0].sendall(hub.encode("EVENT","join-0","theme","neon"))
        for _,file in peers[1:]:
            self.assertEqual(hub.decode(file.readline(256)),["EVENT","join-0","theme","neon"])

    def test_nonloopback_rejected(self):
        with self.assertRaises(ValueError):hub.WorldServer(("0.0.0.0",0))

    def test_reject_malformed(self):
        for raw in (b"SW2|HELLO|x|skell.eq|EQ\n",b"SW1|HELLO|x|skell.eq|has|pipe\n",
                    b"SW1|EVENT|x|theme|bad\ninjected\n",b"\xff\n",b"a"*512+b"\n"):
            self.assertIsNone(hub.decode(raw))
        self.assertIsNone(hub.decode(b"SW1|HELLO|x|skell.eq|\n"))
    def test_duplicate_instance_rejected(self):
        a,af=self.peer("same","skell.eq")
        dup=socket.create_connection(self.server.server_address,timeout=3)
        dup.settimeout(3)
        with dup.makefile("rb") as f:
            dup.sendall(hub.encode("HELLO","same","skell.eq","duplicate"))
            self.assertEqual(hub.decode(f.readline(256))[0],"ERROR")
        dup.close()
        b,bf=self.peer("other","skell.tune")
        self.assertEqual(hub.decode(bf.readline(256))[0],"PEER")
    def test_no_remote_commands(self):
        a,af=self.peer("one","skell.eq")
        b,bf=self.peer("two","skell.tune")
        bf.readline(256);af.readline(256)
        a.sendall(hub.encode("EVENT","one","plugin.setParameter","gain=9"))
        self.assertEqual(hub.decode(bf.readline(256)),["PEER","one","skell.eq","offline"])
    def test_only_skell_key_can_send_musical_key(self):
        sender, sf = self.peer("key-01", "skell.key")
        receiver, rf = self.peer("tune-01", "skell.tune")
        # Clear expected peer announcements.
        sf.readline(256); rf.readline(256)
        sender.sendall(hub.encode("EVENT","key-01","musical.key","11.1"))
        self.assertEqual(hub.decode(rf.readline(256)),
                         ["EVENT","key-01","musical.key","11.1"])
        # Wrong product cannot impersonate the musical key sender.
        receiver.sendall(hub.encode("EVENT","tune-01","musical.key","0.0"))
        self.assertEqual(hub.decode(sf.readline(256))[:2], ["PEER","tune-01"])

    def test_only_skell_key_can_send_full_tuning(self):
        sender, sf = self.peer("key-01", "skell.key")
        receiver, rf = self.peer("tune-01", "skell.tune")
        sf.readline(256); rf.readline(256)
        sender.sendall(hub.encode("EVENT", "key-01", "musical.tuning",
                                "4,1,2773,432500"))
        self.assertEqual(hub.decode(rf.readline(256)),
                         ["EVENT", "key-01", "musical.tuning",
                          "4,1,2773,432500"])
        # No other plugin may impersonate the full tuning publisher.
        receiver.sendall(hub.encode("EVENT", "tune-01", "musical.tuning",
                                  "4,1,2773,432500"))
        self.assertEqual(hub.decode(sf.readline(256))[:2], ["PEER", "tune-01"])

    def test_bad_full_tuning_payload_disconnects(self):
        sender, sf = self.peer("key-01", "skell.key")
        listener, lf = self.peer("tune-01", "skell.tune")
        sf.readline(256); lf.readline(256)
        # Root E (4) is absent from the mask; reject untrusted scale data.
        sender.sendall(hub.encode("EVENT", "key-01", "musical.tuning",
                                "4,1,1,432500"))
        self.assertEqual(hub.decode(lf.readline(256))[:2], ["PEER", "key-01"])

    def test_bad_key_payload_disconnects(self):
        sender, sf = self.peer("key-01", "skell.key")
        listener, lf = self.peer("tune-01", "skell.tune")
        sf.readline(256); lf.readline(256)
        sender.sendall(hub.encode("EVENT","key-01","musical.key","12.1"))
        self.assertEqual(hub.decode(lf.readline(256))[:2], ["PEER","key-01"])

    def test_loopback_only(self):
        self.assertEqual(self.server.server_address[0],"127.0.0.1")

if __name__=="__main__":unittest.main()
