export interface Book {
  greeks(): Float64Array;
  pnl(shocks: number[]): Float64Array;
  delete(): void;
}
export interface Engine {
  price(method: number, size: number, call: boolean, american: boolean, spot: number, strike: number,
    maturity: number, rate: number, dividend: number, vol: number): Float64Array;
  greeks(call: boolean, american: boolean, spots: number[], strike: number, maturity: number,
    rate: number, dividend: number, vol: number, grid: number): Float64Array;
  sviVols(params: number[], maturities: number[], k: number[]): Float64Array;
  volGrid(model: 0 | 1, params: number[], maturities: number[], times: number[], kMin: number[],
    kMax: number[], n: number): Float64Array;
  butterfly(slice: number[], k: number[]): Float64Array;
  hestonVols(params: number[], maturities: number[], k: number[]): Float64Array;
  fitHeston(k: number[], maturities: number[], vols: number[]): Float64Array;
  hedgePath(call: boolean, spot: number, strike: number, maturity: number, rate: number,
    soldVol: number, realizedVol: number, drift: number, cost: number, rebalances: number,
    points: number, seed: number): Float64Array;
  hedgeDistribution(call: boolean, spot: number, strike: number, maturity: number, rate: number,
    soldVol: number, realizedVol: number, drift: number, cost: number, rebalances: number,
    paths: number, seed: number): Float64Array;
  raceAad(periods: number, paths: number): Float64Array;
  raceBump(periods: number, paths: number): Float64Array;
  racePrice(periods: number, paths: number): number;
  Book: new (book: number[], shares: number, spot: number, dividend: number, times: number[],
    rates: number[], maturities: number[], params: number[], treeSteps: number) => Book;
}
declare const create: (options?: { locateFile?: (path: string) => string; wasmBinary?: ArrayBuffer }) => Promise<Engine>;
export default create;
