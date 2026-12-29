package me.krisomoriso.zombies;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import static org.junit.Assert.assertEquals;
public class ExampleInstrumentedTest {
    @Test public void packageName(){
        assertEquals("me.krisomoriso.zombies.dev",InstrumentationRegistry.getInstrumentation().getTargetContext().getPackageName());
    }
}
