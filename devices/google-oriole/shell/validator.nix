{ stdenv }:
stdenv.mkDerivation {
  name = "oriole-check-layout";
  dontUnpack = true;
  buildPhase = ''
    cp ${./layout.h} layout.h
    $CC -O2 -Wall -Wextra -Werror -I. ${./validate.c} -o check
  '';
  installPhase = "install -Dm755 check $out/bin/oriole-check-layout";
}
