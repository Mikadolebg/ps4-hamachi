{ nixpkgs ? import<nixpkgs>{} }:

# OpenOrbis SDK built from GitHub-pinned sources (oo_nixos/). The author's
# own oosdk_use.nix fetches from local checkouts that are not distributed.
#
# The toolchain is pinned to 6bdc88a, the revision the author uses: its
# include/orbis/_types/ime_dialog.h declares `uint16_t* inputTextBuffer`,
# which app/app/gui.cpp relies on (the oo_nixos default, 8d15743, declares
# wchar_t* and gui.cpp no longer compiles).

let
  oosdk = (import ./oo_nixos/default.nix {}).overrideAttrs (o: {
    src = nixpkgs.fetchFromGitHub {
      owner = "OpenOrbis";
      repo = "OpenOrbis-PS4-Toolchain";
      rev = "6bdc88abeef3cec4808ff0ddcdeeb8d367bb10b3";
      sha256 = "0hpr8wdlx605qz1j475f15rmm8gp6f0s6cvgg9mkn5qanclfy3db";
    };
  });
in

nixpkgs.stdenvNoCC.mkDerivation {
  name = "oo_toolchain_use";
  buildInputs = [
    oosdk
    (import ./oo_nixos/LibOrbisPkg.nix {})
    nixpkgs.clang_8.cc
    nixpkgs.lld
    nixpkgs.gdb
  ];
}
