{
  description = "QuantLib C++ benchmark environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { nixpkgs, flake-utils, ... }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs { inherit system; };
        benchmarkPkg = pkgs.stdenv.mkDerivation {
          pname = "quantlib-benchmarks";
          version = "0.1.0";
          src = pkgs.lib.cleanSourceWith {
            src = ./.;
            filter = path: type:
              (pkgs.lib.cleanSourceFilter path type)
              && (builtins.baseNameOf path != "build")
              && (builtins.baseNameOf path != "result");
          };

          nativeBuildInputs = with pkgs; [
            cmake
            ninja
            pkg-config
          ];

          buildInputs = with pkgs; [
            boost
            quantlib
          ];
        };
      in
      {
        packages.default = benchmarkPkg;

        apps.default = {
          type = "app";
          program = "${benchmarkPkg}/bin/binomial_vanilla_benchmark";
          meta.description = "Run the QuantLib binomial vanilla option benchmark";
        };

        devShells.default = pkgs.mkShell {
          packages = with pkgs; [
            boost
            clang
            cmake
            ninja
            pkg-config
            quantlib
          ];
        };
      });
}
