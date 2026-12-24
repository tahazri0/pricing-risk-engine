import create, { type Engine } from "./pre.mjs";
import wasmUrl from "./pre.wasm?url";

export type { Engine };
export const loadEngine = (): Promise<Engine> => create({ locateFile: () => wasmUrl });
