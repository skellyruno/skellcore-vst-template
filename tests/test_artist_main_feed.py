"""Shared signed feed must not publish artist identities without native packages."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from artist_main_registry import register
from preset_feed import export


@unittest.skipUnless(shutil.which('openssl'), 'OpenSSL required for signed feed test')
class ArtistMainFeedTests(unittest.TestCase):
    def test_pending_ids_are_not_published(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            catalog = root / 'catalog'
            raw = b'publisher fixture only'
            h = hashlib.sha256(raw).hexdigest()
            revision = catalog / 'revisions' / 'old_main' / (h + '.skellpreset')
            revision.parent.mkdir(parents=True)
            revision.write_bytes(raw)
            old = {'schema': 1, 'artists': {'old': {'name': 'Old'}}, 'presets': {'old_main': {'artist_id': 'old', 'name': 'Old Main', 'category': 'main', 'latest': h, 'revisions': [{'sha256': h, 'status': 'approved'}]}}}
            key = root / 'test.pem'
            public = root / 'public.pem'
            subprocess.run(['openssl', 'genpkey', '-algorithm', 'RSA', '-pkeyopt', 'rsa_keygen_bits:2048', '-out', str(key)], check=True, capture_output=True)
            subprocess.run(['openssl', 'pkey', '-in', str(key), '-pubout', '-out', str(public)], check=True, capture_output=True)
            for channel in ('trial', 'release'):
                manifests = []
                for name, data in (('before', old), ('after', register(old))):
                    (catalog / 'catalog.json').write_text(json.dumps(data))
                    dest = root / (channel + '-' + name)
                    count = export(catalog, dest, key, 'skell-preset', channel, 1, 1, lambda p: p.read_bytes() == raw, lambda _: False)
                    self.assertEqual(count, 1)
                    self.assertEqual(list((dest / 'objects').iterdir()), [dest / 'objects' / (h + '.skellpreset')])
                    subprocess.run(['openssl', 'dgst', '-sha256', '-verify', str(public), '-signature', str(dest / 'manifest.sig'), str(dest / 'manifest.tsv')], check=True, capture_output=True)
                    manifests.append((dest / 'manifest.tsv').read_bytes())
                self.assertEqual(manifests[0], manifests[1])


if __name__ == '__main__':
    unittest.main()
