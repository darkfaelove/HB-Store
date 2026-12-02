
# HB Store (Homebrew Store)

  

HB Store is a PlayStation Vita homebrew store forked from
[BetterHomebrewBrowser](https://github.com/Ibrahim778/BetterHomebrewBrowser).
The default build is now a **VitaSDK-native experimental alpha** with a
simpler vita2d browser and a private, opt-in SceShell download helper. VitaDB
and CBPS DB remain. Original copyright notices, contributor credits and the
GPL-3.0 license are preserved.

**This is not a device-tested release.** It builds a VPK, but launching it and
injecting the helper have not been verified on a physical Vita. Downloaded
VPKs are saved for **manual installation in VitaShell**; automatic installation,
native download notifications, screenshots, search, custom sources and the
original translated PAF UI are not part of this first native alpha.

## TLS and tls_fixer

Both native binaries statically link curl with Mbed TLS. They read the system
PEM certificate bundle at `vs0:data/external/cert/CA_LIST.cer` with peer and
hostname verification enabled. Only HTTPS is allowed, including redirects.

[tls_fixer](https://github.com/devnoname120/vita_tls_fixer) **Full** can refresh
that CA bundle. The native port does **not** require or detect its kernel
plugin, use its Sony HTTP replacement, or copy its module hooks. This replaces
the legacy implementation's hard requirement for `tls_fixer_kernel`.
If installing tls_fixer, follow its own compatibility instructions; do not
stack it with iTLS-Enso or vitals. HB Store does not write `vs0:`, change taiHEN
boot configuration, or install tls_fixer itself.

## Sources and transport

- **VitaDB:** `https://www.rinnegatamante.eu/vitadb/list_hbs_json.php`
- **CBPS DB:** `https://raw.githubusercontent.com/KuromeSan/cbps-db/master/cbpsdb.csv`
- Use **L/R** to switch sources and **TRIANGLE** to refresh. HTTP-only packages
  are omitted rather than downgraded or silently upgraded.
- A failed or empty catalog does not replace the list or cache. Host-side
  probes returned 657 CBPS CSV rows, but VitaDB returned `[]` from the official
  endpoint, also used by VitaDB Downloader. No alternate domain was guessed.
- **SQUARE** explains and offers to enable the experimental SceShell helper.
  It has its own static TLS client, heap and worker thread, and does not hook
  shared HTTP/SSL/PAF code. It is **not** the Sony SceDownload service.
- **X** opens details and then a download confirmation. **SELECT** shows jobs
  and cancellation. **START** exits the browser.
- Saved files go to `ux0:data/HBStore/downloads`. Install `.vpk` files with
  VitaShell; extract `.data` archives manually, following the app author's
  instructions. No untrusted archive is automatically extracted or promoted.
- The helper is session-only: reboot removes it; re-enable it to retry jobs
  interrupted while running. See [the alpha notes](docs/vitasdk-alpha.md).

## Build and validation

Requires CMake 3.20+, GNU Make and a hard-float VitaSDK installation with
`curl-mbedtls`, `taihen`, and `libvita2d` and their dependencies. Jansson 2.15.1
is fetched with a pinned SHA-256 and built non-PIC (the prebuilt PIC variant
cannot be converted by `vita-elf-create`).

```sh
export VITASDK=/absolute/path/to/vitasdk
export PATH="$VITASDK/bin:$PATH"
bash tools/build-vitasdk.sh
```

Output: `build-vitasdk/native/HBStore-0.2.0-alpha.vpk`, title ID `HBST00001`.
It can coexist with BetterHomebrewBrowser. Original embedded artwork is
retained. The VPK packages both SELF binaries and dependency license notices.
See [toolchain versions, architecture and device checklist](docs/vitasdk-alpha.md).

Host tests require Python 3, G++, pkg-config, Jansson/libcurl development
packages and OpenSSL:

```sh
python3 -m unittest discover -s tests -v
```

The behavioral tests compile the native parser, queue and transport with
AddressSanitizer/UndefinedBehaviorSanitizer, and exercise trusted/untrusted
HTTPS, hostname mismatch, redirect downgrade refusal, cancellation, HTTP
errors, size bounds and completed files. Host transport tests use the host's
libcurl TLS backend, **not Vita Mbed TLS**. The legacy source-contract tests
are also retained; neither set substitutes for hardware tests.

The original Sony-SDK implementation remains in `src/`, `common/`, and
`bhbb_dl/` for reference, selected only with `-DHBSTORE_LEGACY=ON` in a separate
build directory. It still requires Sony PSP2 SNC/VitaDevelopmentSuite; it is
not linked into the default native VPK.

  

# Original upstream features (legacy UI, not this alpha)

The screenshots and translation instructions below describe the original
Sony-SDK app. They are preserved as upstream history, **not** feature claims
for the new VitaSDK-native alpha.

#### It can download from various sources, meaning a larger content library to chose from
<div>
<center>
	<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/vitadb_icon.png" height="100" />
	<img  src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/cbpsdb_icon.png" height="100"/>
</center>
</div>
<h4> It is designed to be sleek and easy to use with a nice UI </h4>
<div>
	<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/ui1.png" width="350" />
	<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/ui2.png" width="350" />
</div>

 #### It can download files in the background just like the official store and will install with a native-looking UI along with proper notifications to complete the look
<div>
<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/download1.png" width="300" />
<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/download2.png" width="300" />
<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/download3.png" width="300" />
<img src="https://raw.githubusercontent.com/Ibrahim778/BetterHomebrewBrowser/InDev/imgs/download4.png" width="300" />
</div>
<h4>It also supports several languages</h4>

## Adding a new language

  

(Instructions by [GrapheneCt](https://github.com/GrapheneCt))

  

- Use [English locale](https://github.com/Ibrahim778/BetterHomebrewBrowser/blob/master/resource/locale/en.xml) as base. Name your translation XX.xml, where XX is language code.

Supported language codes can be seen [here](https://github.com/Ibrahim778/BetterHomebrewBrowser/blob/master/resource/bhbb_plugin.xml#L365) (id attribute).

- Submit your translation as pull request, it will be added in the next release.

  

# Credits

  

### @GrapheneCt
 -  ScePaf reversing
 -  EMPVA (Reference)
 -  NetStream (Reference) 
 -  CXML Compiler (Not Released)
 -  SceIPMI & SceDownload reversing

### @CreepNT
- SceDownload reversing

### @Princess-of-sleeping
- Help with debugging and development
- Reversing SceLsdb notifications (SceShell notice PoC)

### @SKGleba & TheFlow
- bgvpk & Download Enabler (basis for bhbb_dl)

### CBPS
- Original SceDownload PoC

### Beta Testers
- @SomeOnPC
- @ShadowKnight1620
- @Koutsie
- @SparklingPheonix
- @gl33ntwine

### Translators
- @isage - RU
- @S1ngyy - DE
- @CreepNT - FR
- @Princess-of-sleeping - JA
- @maniek6666 - PL
- @michael-moon-lee - ZH 
- @Sfresneda - ES 
- @gilgilgan - KO 
- @Koutsie - FI 
- @ganona - IT 
- @iveurne - PT-BR

Livearea assets by SomeonPC  

## Donations

If you like my work, you can support me via [PayPal](https://www.paypal.com/paypalme/GloveTekLtd)