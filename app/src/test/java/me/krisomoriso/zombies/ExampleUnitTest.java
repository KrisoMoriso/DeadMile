package me.krisomoriso.zombies;
import org.junit.Test;
import static org.junit.Assert.assertEquals;
public class ExampleUnitTest {
    @Test public void portraitPlayfield() {
        assertEquals(900, Playfield.width(2560, 1600));
        assertEquals(675, Playfield.width(1920, 1200));
        assertEquals(1080, Playfield.width(1080, 2340));
        assertEquals(1080, Playfield.width(1080, 1920));
        assertEquals(450, Playfield.width(800, 800));
    }
    @Test public void pacing() {
        for(int hz:new int[]{60,90,120,144}) for(int fps:new int[]{30,60,120}){
            Pacer p=new Pacer();
            int frames=0;
            for(int i=0;i<10*hz;i++) if(p.due(i*1000000000L/hz,fps)) frames++;
            assertEquals(10*Math.min(fps,hz),frames);
        }
    }
}
