# Apply after the shell overlays, without changing the signed stage-2 seed.
old: {
  patches = (old.patches or []) ++ [ ./display.patch ];
  postPatch = (old.postPatch or "") + ''
    cp ${./frame.h} wake-frame.h
    cp ${./check-frame.h} check-frame.h
  '';
}
