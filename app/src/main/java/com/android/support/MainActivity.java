package com.android.support;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;

public class MainActivity extends Activity {
  public String GameActivity = "com.unity3d.player.UnityPlayerActivity";
  public boolean hasLaunched = false;

  // To call onCreate, please refer to README.md
  @Override
  protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);
    if (!hasLaunched) {
      try {
        Class<?> game = Class.forName(GameActivity);
        // Имя должно совпадать с LOCAL_MODULE в Android.mk
        System.loadLibrary("HarshitController");
        startActivity(new Intent(this, game));
        hasLaunched = true;
      } catch (ClassNotFoundException e) {
        // Свой APK: открываем превью меню
        startActivity(new Intent(this, android.app.NativeActivity.class));
        finish();
      }
    }
  }

}
