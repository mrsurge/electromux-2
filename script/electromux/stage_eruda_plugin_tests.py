"""Prepare an offline test copy of the DevTools fixture with Eruda's nine optional plug-ins."""
import hashlib
import io
import json
from pathlib import Path
import shutil
import sys
import tarfile
import urllib.request

# These are the versions requested by Eruda 3.4.3's own Load Plugin snippets.
PLUGINS = {
    'benchmark': ('2.0.1', 'f9d4bffaec357c97e3912168595e0349ed528674d3fd7a4641d6e171789e162f'),
    'code': ('2.2.0', '63d9806d832b18bab75829f678e70c501a8ebdf411ef98988b5ff17dd73e8336'),
    'features': ('2.1.0', '8316cd0bbf9d869cb8127c2cc34959530d684242a300bb0767a3030632c2d82e'),
    'geolocation': ('2.1.0', '1989dc01017a222f1d4b4125aea0166397eb4660c0660abc40ec6acf0ba1b601'),
    'monitor': ('1.1.1', '483b357d51d2a50cde65c9ea539e8e53a54248ca0ac9f7385b9e5428863c3481'),
    'orientation': ('2.1.1', '162b24889e9ba45bbd0fc373e175072b2d44f0383a522c3ea795a8871d24d434'),
    'timing': ('2.0.1', '245efbb21c662fd2a89ee2a6e9f6ac6fa087930a9a785ef79945b31c7f969ccf'),
    'touches': ('2.1.0', '56b98e2f1a3d00b5bab93860c56200697dd25d1a6fbb86d31da42eeec6a12c34'),
    'vue': ('1.1.1', 'd8bd19f1f4b0557358a366920343d60ca1fa6fade6f3da99a8cbb4666d8cb0f3'),
}
fixture = Path(__file__).resolve().parents[2] / 'spec/fixtures/electromux/devtools-app'
destination = Path(sys.argv[1])
shutil.copytree(fixture, destination)
for name, (version, digest) in PLUGINS.items():
    package = f'eruda-{name}'
    url = f'https://registry.npmjs.org/{package}/-/{package}-{version}.tgz'
    with urllib.request.urlopen(url, timeout=30) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f'Unexpected archive for {package} {version}')
    with tarfile.open(fileobj=io.BytesIO(data)) as archive:
        root = destination / 'vendor' / name
        root.mkdir(exist_ok=True)
        files = ['package.json', f'{package}.js']
        if 'package/LICENSE' in archive.getnames():
            files.append('LICENSE')
        for filename in files:
            with archive.extractfile('package/' + filename) as member:
                (root / filename).write_bytes(member.read())
(destination / 'vendor/plugins.json').write_text(json.dumps(list(PLUGINS)))
