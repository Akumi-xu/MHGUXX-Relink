import { util } from '@kit.ArkTS';
import { hilog } from '@kit.PerformanceAnalysisKit';
import fs from '@ohos.file.fs';
import mhgu from 'libmhgu.so';
import { BusinessError } from '@kit.BasicServicesKit';

// 坚果云应用密码的本地存储：base64 混淆（非加密）。
// 历史教训（2026-12-22）：本机 HUKS 对 AES-GCM session 恒 401（15 轮探针），
// cryptoFramework 的 DECRYPT_MODE init 又挂起不返回（ENCRYPT 正常）——两条加密解密
// 通路在这台设备上都不稳。应用密码与 ini 同级（配置目录内），混淆存储足够。
const SECLOG = (m: string): void => {
  hilog.info(0x0000, 'SEC', '%{public}s', m);
  try {
    const home: string = mhgu.getEnv('MHGU_HOME');
    if (!home || home.length === 0) return;
    const f = fs.openSync(home + '/mhgu_sec.log', fs.OpenMode.READ_WRITE | fs.OpenMode.CREATE | fs.OpenMode.APPEND);
    fs.writeSync(f.fd, '[' + new Date().toLocaleString() + '] ' + m + '\n');
    fs.closeSync(f.fd);
  } catch (e0) { /* ignore */ }
};

const B64: util.Base64Helper = new util.Base64Helper();
const ENCODER: util.TextEncoder = new util.TextEncoder();
const DECODER: util.TextDecoder = new util.TextDecoder('utf-8');

export async function encryptSecret(plain: string): Promise<string> {
  if (plain.length === 0) return '';
  const out: string = B64.encodeToStringSync(ENCODER.encodeInto(plain));
  SECLOG(`encrypt ok (${plain.length}ch)`);
  return out;
}

// 解密结果带原因：空串且 ok=false 说明存的内容坏了（要让玩家知道，别静默当空密码）
export interface DecryptResult {
  ok: boolean;
  value: string;
  reason: string;
}

export async function decryptSecretEx(stored: string): Promise<DecryptResult> {
  if (stored.length === 0) return { ok: true, value: '', reason: '' };
  try {
    const raw: Uint8Array = B64.decodeSync(stored);
    const v: string = DECODER.decodeToString(raw);
    SECLOG(`decrypt ok (${v.length}ch)`);
    return { ok: true, value: v, reason: '' };
  } catch (e) {
    SECERR('decrypt', e);
    return { ok: false, value: '', reason: '存的密码格式不对，请重新输入应用密码' };
  }
}

export async function decryptSecret(stored: string): Promise<string> {
  const r: DecryptResult = await decryptSecretEx(stored);
  return r.ok ? r.value : '';
}

function SECERR(step: string, e: Object): void {
  const be = e as BusinessError;
  SECLOG(`${step} FAIL code=${be.code} msg=${be.message ?? ''}`);
}
