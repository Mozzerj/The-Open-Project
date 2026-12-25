// Optional editor hints for mission callbacks in this folder. Only JavaScript
// modules listed in package.json are loaded by the game.
interface MissionSnapshot {
    readonly seconds: number;
    readonly x: number;
    readonly y: number;
    readonly z: number;
    readonly score: number;
    readonly vehicle: number;
}
type MissionHandler = (state: MissionSnapshot) => void;
declare const mission: {
    readonly restored: boolean;
    get<T>(key: string, fallback: T): T;
    get(key: string): unknown;
    set(key: string, value: unknown): void;
    move(group: number | number[], points: [number, number][]): void;
    patrol(group: number | number[], points: [number, number][]): void;
    hold(group: number | number[]): void;
    onStart(fn: MissionHandler): void;
    onScore(fn: MissionHandler): void;
    onVehicleChange(fn: MissionHandler): void;
    onEnter(x: number, z: number, radius: number, fn: MissionHandler): void;
    after(seconds: number, fn: MissionHandler): void;
    every(seconds: number, fn: MissionHandler): void;
    setInfantry(enabled: boolean): void;
    setFrozen(enabled: boolean): void;
    objective(text: string): void;
};
declare module "rules" {
    export const target: number;
}
