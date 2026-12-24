import type { Answer, Job } from "./worker";

/** One background copy of the engine. */
export class Background {
  private worker = new Worker(new URL("./worker.ts", import.meta.url), { type: "module" });
  private waiting = new Map<number, (a: Answer) => void>();
  private next = 0;

  constructor() {
    this.worker.onmessage = ({ data }: MessageEvent<Answer>) => {
      this.waiting.get(data.id)?.(data);
      this.waiting.delete(data.id);
    };
  }
  run(name: Job["name"], ...args: unknown[]): Promise<Answer> {
    const id = this.next++;
    return new Promise((resolve, reject) => {
      this.waiting.set(id, (a) => (a.error ? reject(new Error(a.error)) : resolve(a)));
      this.worker.postMessage({ id, name, args } satisfies Job);
    });
  }
}

export const background = [new Background(), new Background()] as const;
