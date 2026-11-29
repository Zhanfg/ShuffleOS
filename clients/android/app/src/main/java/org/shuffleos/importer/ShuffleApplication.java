package org.shuffleos.importer;
import android.app.Application;
import com.google.android.material.color.DynamicColors;
public final class ShuffleApplication extends Application {
    @Override public void onCreate(){super.onCreate();DynamicColors.applyToActivitiesIfAvailable(this);}
}
