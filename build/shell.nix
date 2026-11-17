{ nixpkgs ? import<nixpkgs>{} }:

# Build environment of the project. Use it through build/build.sh, which pins
# nixpkgs (build/pins.env) -- a plain `nix-shell` would take whatever nixpkgs
# the machine has.

let
  oosdk = import ./openorbis/oosdk_use_github.nix {};
  # Unwrapped on purpose: the cc-wrapper adds -fPIE and hardening flags that
  # break blobs/Makefile (-no-pie -Ttext=0x60000000).
  gcc = nixpkgs.gcc-unwrapped;
  yasm = nixpkgs.yasm;
  git = nixpkgs.git;
in

oosdk.overrideAttrs (o: {
  buildInputs = o.buildInputs ++ [ gcc yasm git ];
  # Outside NixOS, the unwrapped gcc cannot find libgcc_s / libc by itself.
  LIBRARY_PATH = "${gcc.lib}/lib:${nixpkgs.glibc}/lib";
})
