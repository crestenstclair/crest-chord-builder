# License and corresponding source

[Crest Composer, Crest Chord Reference and Crest Chord Builder](https://github.com/crestenstclair/crest-chord-builder)
are available under GNU AGPL version 3 only, without warranty. The macOS
plug-ins include the full license (`LICENSE.txt`), copyright and source
information (`NOTICE.txt`) and upstream notices in `Contents/Resources/Licenses/`.
The web build carries `LICENSE.txt`, `NOTICE.txt` and dependency notices too.

## Dependencies

Both plug-ins use the **AGPLv3** option for the unmodified
[JUCE 8.0.12 modules](https://github.com/juce-framework/JUCE/tree/29396c22c93392d6738e021b83196283d6e4d850/modules)
by Raw Material Software Limited. `JUCE.md` is the original dual-license notice.
The pinned checkout includes Steinberg's MIT-licensed VST3 SDK and the source
for the bundled graphics, compression and audio libraries. VST is a trademark
of Steinberg Media Technologies GmbH.

Chord Reference embeds the web app, including [Marked 17.0.1](https://github.com/markedjs/marked/tree/v17.0.1),
[VexFlow 4.2.5](https://github.com/0xfe/vexflow/tree/4.2.5) with
[Bravura](https://github.com/steinbergmedia/bravura), and the
[Go WebAssembly runtime](https://go.dev/dl/). The lockfile pins the npm
packages. Third-party software and fonts retain their upstream licenses.

## Historical Chord Reference 1.0.0 backup

The `1794880059122` backup previously tracked under `output/plugin-backups/`
is covered by the same AGPLv3 grant for Crest code. Its executable SHA-256 is
`7cf963e56bd97070e5b35c9a5b3c9f7dda3d5ac58b05fbd927a003d0d1ab6d9a`.
The [original Crest source and build scripts](https://github.com/crestenstclair/crest-chord-builder/tree/2e38da55cd3c10f453d5cea481e5275cf0a13ec8)
and [JUCE source](https://github.com/juce-framework/JUCE/archive/29396c22c93392d6738e021b83196283d6e4d850.tar.gz)
are available at no charge. See the [license](https://github.com/crestenstclair/crest-chord-builder/blob/main/LICENSE)
and [grant](https://github.com/crestenstclair/crest-chord-builder/blob/main/NOTICE)
added after that snapshot.

To build that version, check out the linked commit, use Go 1.26.4, Node 20+,
Python 3, CMake 3.22+ and Apple's command line tools. Run `npm ci` and
`npm run build:plugin` (universal arm64/x86_64). For the backup's deployment
target, change `-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0` to `26.0` in
`scripts/build-plugin.mjs` before building. The original WebAssembly was
built before the source commit, with Git metadata for a modified `27eda51`
checkout. Timestamps, Git metadata and signatures can affect binary hashes.
See `plugin/README.md` in that checkout for installation instructions.
