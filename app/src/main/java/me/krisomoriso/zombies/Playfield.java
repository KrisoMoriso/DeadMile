package me.krisomoriso.zombies;

final class Playfield {
    // Keep tall phones edge-to-edge and cap wide windows at 9:16.
    static int width(int available, int height) {
        return Math.min(available, Math.round(height * 9f / 16f));
    }
}
