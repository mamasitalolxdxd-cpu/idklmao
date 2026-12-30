{
  description = "underterm: a fast, light terminal for Wayland and X11";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      each = f: nixpkgs.lib.genAttrs [ "x86_64-linux" "aarch64-linux" ]
        (system: f nixpkgs.legacyPackages.${system});
    in {
      packages = each (pkgs: rec {
        default = underterm;
        underterm = pkgs.stdenv.mkDerivation {
          pname = "underterm";
          version = builtins.head (builtins.match ".*\nVERSION = ([0-9.]+)\n.*"
            (builtins.readFile ./config.mk));
          src = self;
          nativeBuildInputs = with pkgs; [ pkg-config wayland-scanner ncurses ];
          buildInputs = with pkgs; [
            wayland wayland-protocols libxkbcommon pixman fontconfig freetype
            harfbuzz libpng zlib libx11 libxext libxft libxrender libxcb imlib2
          ];
          enableParallelBuilding = true;
          makeFlags = [
            "PREFIX=${placeholder "out"}"
            "WLPROTODIR=${pkgs.wayland-protocols}/share/wayland-protocols"
          ];
          preInstall = ''
            export TERMINFO=$out/share/terminfo
            mkdir -p $TERMINFO
          '';
          meta = {
            description = "Fast, light terminal for Wayland and X11, drawn on the CPU";
            homepage = "https://github.com/tarilka0gg/underterm";
            license = pkgs.lib.licenses.mit;
            platforms = pkgs.lib.platforms.linux;
            mainProgram = "underterm";
          };
        };
      });
    };
}
