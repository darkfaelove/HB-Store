
# HB Store (Homebrew Store)

  

HB Store is a PlayStation Vita homebrew store forked from
[BetterHomebrewBrowser](https://github.com/Ibrahim778/BetterHomebrewBrowser).
It retains VitaDB and CBPS DB, along with the upstream background-download
integration. Original copyright notices, contributor credits and the GPL-3.0
license are preserved.

## TLS setup

HB Store requires [tls_fixer](https://github.com/devnoname120/vita_tls_fixer)
on all firmware versions. Install its current release with VitaShell, open its
installer, select **Full** (System HTTP provider and certificates are needed),
and let the installer reboot the Vita. Browser-only or certificates-only
installation is not sufficient. HB Store does not install plugins, alter
taiHEN configuration, or reboot your device itself.

Do not install iTLS-Enso or vitals alongside tls_fixer: upstream documents
them as incompatible and handles their removal during installation. Follow
the tls_fixer installation instructions rather than stacking TLS plugins.

The startup check detects `tls_fixer_kernel`; this is only a prerequisite.
It cannot distinguish Full installation from a browser-only coordinator,
prove provider activation, or guarantee a successful TLS handshake.

## Sources and transport

- **VitaDB:** `https://www.rinnegatamante.eu/vitadb/list_hbs_json.php`
- **CBPS DB:** `https://raw.githubusercontent.com/KuromeSan/cbps-db/master/cbpsdb.csv`
- Both remain selectable in the source settings. Existing additional sources
  are retained.
- Download URL selection no longer rewrites HTTPS to HTTP. Sources that
  supply HTTP themselves are not automatically upgraded.
- Explicit curl downloads now request peer and hostname verification.
  The bundled upstream libcurl and PafFileExt are retained; tls_fixer is not
  a drop-in TLS library for every curl backend.
- **Background-download limitation:** downloads execute through SceDownload in
  SceShell. The inspected tls_fixer release excludes SceShell from its modern
  System HTTP provider. Successful URL validation in HB Store therefore does
  not guarantee a background download will succeed. Modern-TLS-only hosts may
  fail; this fork does not silently retry over HTTP.

## Build and validation

This project requires the Sony PSP2 SNC SDK and VitaDevelopmentSuite, including
the Sony resource compiler. A standard VitaSDK-only environment is not enough.
Use the existing CMake toolchain with `SCE_PSP2_SDK_DIR` and `SCE_ROOT_DIR`
configured; the package target is now `HBStore.vpk`.

HB Store uses the separate title ID `HBST00001` and loads its background helper
from that application's installation directory. It can be installed alongside
the original title. Existing icon-cache paths are deliberately retained;
internal `bhbb_*` module/resource names are compatibility identifiers, not
user-facing branding. Original embedded artwork is retained in this change.

Run the SDK-independent source-contract checks with:

```sh
python3 -m unittest discover -s tests -v
```

These checks do not compile or execute the Vita application. Before a release,
build with the required SDK and follow [the device checklist](docs/device-testing.md).

  

# Features  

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