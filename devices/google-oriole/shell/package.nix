# Keep the original seed and switch ABI intact. Only a separately packed
# boot-only upgrade uses this hardware process. No personal layout is baked in.
{ pkgs, bootstrap }:
(bootstrap.overrideAttrs (old: {
  name = "oriole-shell";
  patches = [ ./integration.patch ./rejoin.patch ./connected.patch ];
  postPatch = ''
    cp ${./layout.h} layout.h
    cp ${./pin.h} pin.h
    cp ${./apps.h} apps.h
    cp ${./desktop.h} desktop.h
    cp ${./connected-sleep.h} connected-sleep.h
    cp ${./check-shell.h} check-shell.h
    cp ${./remember.h} remember.h
    cp ${./check-rejoin.h} check-rejoin.h
  '';
  buildInputs = old.buildInputs ++ [ pkgs.pkgsStatic.libsodium pkgs.pkgsStatic.nettle ];
  NIX_CFLAGS_COMPILE = "-DORIOLE_NETWORK_UPDATE";
  NIX_LDFLAGS = "-lsodium -lnettle";
  installPhase = ''
    install -Dm755 oriole-ui $out/bin/oriole-ui
    install -Dm755 check $out/bin/oriole-shell-test
  '';
})).overrideAttrs (import ../wake/package.nix)
