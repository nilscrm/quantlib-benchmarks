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
        referenceOutputsPkg = pkgs.runCommand "binomial-vanilla-reference-outputs" {} ''
          mkdir -p "$out/bin"
          ln -s "${benchmarkPkg}/bin/binomial_vanilla_reference_outputs" "$out/bin/binomial_vanilla_reference_outputs"
        '';
      in
      {
        packages.default = benchmarkPkg;
        packages.binomial-vanilla-benchmark = benchmarkPkg;
        packages.binomial-vanilla-reference-outputs = referenceOutputsPkg;

        apps.default = {
          type = "app";
          program = "${benchmarkPkg}/bin/binomial_vanilla_benchmark";
          meta.description = "Run the QuantLib binomial vanilla option benchmark";
        };
        apps.binomial-vanilla-reference-outputs = {
          type = "app";
          program = "${referenceOutputsPkg}/bin/binomial_vanilla_reference_outputs";
          meta.description = "Generate CSV reference outputs for BinomialVanillaEngine";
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
