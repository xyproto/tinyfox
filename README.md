## TinySurf

![TinySurf logo](img/tinysurf.png)

This is a lightweight browser written in C that uses GTK4. It's a fork of NetSurf.

### Building

cmake -B build && cmake --build build

Subsequent builds can use `cmake --build build` directly. Keep the build
directory to reuse compiled objects and unchanged generated JavaScript
bindings, including across CMake reconfiguration.

### Address bar

Bare words such as `acid3` and phrases search with the selected search engine
(DuckDuckGo by default). Domains, IP addresses and `localhost` without a scheme
use HTTPS. Explicit schemes such as `http://` are
preserved. If DNS cannot resolve a typed HTTP(S) hostname, TinySurf tries it
once with `www.` prepended. HTTP errors and other connection failures do not
trigger this retry.

### Screenshots

To capture the browser window after ten seconds and quit, pass an image path
and optionally a URL or local file:

```
tinysurf --screenshotquit screenshot.png http://acid3.acidtests.org/
```

PNG (`.png`) and JPEG (`.jpg` or `.jpeg`) are supported. Without a URL,
TinySurf opens its configured homepage. The command exits with a nonzero status
if the screenshot cannot be saved or the window is closed before capture.

### Website compatibility

TinySurf identifies as desktop Firefox 140 on Linux in HTTP requests and
JavaScript, including when running on Windows. This helps avoid unsupported
browser pages; it does not imply full Firefox feature support.

Image-selection challenges support floated tile layouts and clicking labels
whose checkboxes are hidden by CSS. Mouse press, release and click events are
also delivered inside embedded frames. Challenges still require manual
completion, and their providers may impose additional browser requirements.
DuckDuckGo image challenges have been verified interactively. Google's
reCAPTCHA checkbox responds, but its challenge popup is not yet verified
working.

### General info

* Version: 1.1.13
* License: MIT and GPL2, see the `LICENSE` file for more information.
