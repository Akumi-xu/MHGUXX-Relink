import { UIAbility, AbilityConstant, Want } from '@kit.AbilityKit';
import { window } from '@kit.ArkUI';
import { hilog } from '@kit.PerformanceAnalysisKit';
import mhgu from 'libmhgu.so';

export default class EntryAbility extends UIAbility {
  // 前后台 -> SDL 生命周期事件（runtime 在 WILL_ENTER_BACKGROUND 重置触屏按键、停震动；Android 的 SDL Activity 同款）
  onBackground(): void {
    AppStorage.setOrCreate<boolean>('inForeground', false);  // (云存档提示：后台不弹，回来再弹)
    try { mhgu.appEvent(1); } catch (e) { /* core not loaded yet */ }
  }
  onForeground(): void {
    AppStorage.setOrCreate<boolean>('inForeground', true);
    try { mhgu.appEvent(0); } catch (e) { /* ignore */ }
  }
  onCreate(want: Want, launchParam: AbilityConstant.LaunchParam): void {
  }
  onWindowStageCreate(windowStage: window.WindowStage): void {
    // loading 页 = startWindow（module.json5 的 startWindowIcon / startWindowBackground），
    // 原生核心起来之前屏幕上就是它，这里不另做 ArkTS loading 页面。
    windowStage.loadContent('pages/Index', (err) => {
      if (err.code) hilog.error(0x4D4755, 'MHGUShell', 'loadContent failed: %{public}d', err.code);
      // 沉浸式全屏：画面铺到状态栏/导航栏底下，横屏时底部不留白条。
      try {
        const win: window.Window = windowStage.getMainWindowSync();
        win.setWindowLayoutFullScreen(true);
        win.setWindowSystemBarEnable([]);
        win.setWindowKeepScreenOn(true);
      } catch (e) {
        hilog.warn(0x4D4755, 'MHGUShell', 'fullscreen setup failed: %{public}s', JSON.stringify(e));
      }
    });
  }
}
