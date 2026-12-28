package me.krisomoriso.zombies;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.SoundPool;

final class Sounds {
    private final SoundPool pool =
        new SoundPool.Builder()
            .setMaxStreams(6)
            .setAudioAttributes(
                new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).build())
            .build();
    private final int[] samples = new int[5];
    private final float[] volume = {.18f, .22f, .55f, .5f, .42f};
    Sounds(Context context) {
        int[] ids = {R.raw.shot, R.raw.kill, R.raw.hurt, R.raw.upgrade, R.raw.boom};
        for (int i = 0; i < samples.length; i++) samples[i] = pool.load(context, ids[i], 1);
    }
    void play(int mask) {
        for (int i = 0; i < samples.length; i++)
            if ((mask & (1 << i)) != 0)
                pool.play(samples[i], volume[i], volume[i], i, 0, 1);
    }
    void pause() {
        pool.autoPause();
    }
    void release() {
        pool.release();
    }
}
