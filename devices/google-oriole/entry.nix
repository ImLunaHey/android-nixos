{ pkgsStatic, localRoot ? false }:
pkgsStatic.stdenv.mkDerivation {
  name = "oriole-entry";
  dontUnpack = true;
  buildPhase = ''
    $CC ${if localRoot then "-DORIOLE_LOCAL_ROOT" else ""} -Os -static -Wall -Wextra -Werror -s ${./entry.c} -o oriole-entry
    $CC ${if localRoot then "-DORIOLE_LOCAL_ROOT" else ""} -Os -static -Wall -Wextra -Werror -DCHECK_ENTRY ${./entry.c} -o check-entry
    ./check-entry
  '';
  installPhase = "install -Dm755 oriole-entry $out/bin/oriole-entry";
}
