import { loadEngine } from "./load";

// Long calculations run here so that the page never freezes.
type Name = "fitHeston" | "hedgeDistribution" | "raceAad" | "raceBump" | "racePrice";
export interface Job { id: number; name: Name; args: unknown[] }
export interface Answer { id: number; value: Float64Array | number; ms: number; error?: string }

const engine = loadEngine();
self.onmessage = async ({ data }: MessageEvent<Job>) => {
  const e = await engine;
  const run = e[data.name] as (...args: unknown[]) => Float64Array | number;
  const start = performance.now();
  try {
    const value = run(...data.args);
    self.postMessage({ id: data.id, value, ms: performance.now() - start } satisfies Answer);
  } catch (error) {
    self.postMessage({ id: data.id, value: NaN, ms: 0, error: String(error) } satisfies Answer);
  }
};
