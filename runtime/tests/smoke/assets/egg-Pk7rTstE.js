// SPDX-License-Identifier: AGPL-3.0-only
// Imported by smoke.js: named like the game's egg chunk (egg-HASH8.js), with the marker of gamefix.c's
// "hatched Pokemon build their battle info on use (hatch)" rule but not the code it rewrites, as a
// game update that changed that code would be. Compiling it must log that the rule wasn't applied
// (tests/smoke/expect-log.txt). The game's helper keeps its name; its caller is now a field.
export class EggHatch {
  generatePlayerPokemonHelper() { return 1; }
  generatePlayerPokemon = () => this.generatePlayerPokemonHelper();
}
