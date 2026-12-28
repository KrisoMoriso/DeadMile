package me.krisomoriso.zombies;

final class Pacer {
    private long deadline;
    void start(long now, int fps) {
        deadline = now + 1000000000L / fps;
    }
    boolean due(long now, int fps) {
        if (now + 200000 < deadline)
            return false;
        long period = 1000000000L / fps;
        if (now - deadline >= period)
            deadline = now;
        deadline += period;
        return true;
    }
}
