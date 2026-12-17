# Why a private key is checked in

`espruino_dfu_private_key.pem` is **not a secret**. It is Espruino's own DFU
signing key, published in Espruino's repository at
`targets/nrf5x_dfu/dfu_private_key.pem`. Espruino's Bangle.js 2 build signs
its firmware with it (`boards/BANGLEJS2.py`, `DFU_PRIVATE_KEY`). Its public
half is compiled into the bootloader on every Bangle.js 2
(`targets/nrf5x_dfu/dfu_public_key.c`). `tools/check_dfu.py` carries that
public key and confirms the two match.

Espruino publishes it on purpose: anyone may build and install their own
firmware on a watch they own. It also means the signature proves nothing
about *who* built a zip. It only proves the zip will be accepted. Only install
zips you built yourself or got from a source you trust.

If you ever want installs locked to your own builds only, you'd need a
bootloader with your own public key in it. That's a bigger, riskier step,
because replacing the bootloader is the one thing that can brick the watch.
It's not something JMC OS does.
