import { cryptoFramework } from '@kit.CryptoArchitectureKit';
import { util } from '@kit.ArkTS';
import { hilog } from '@kit.PerformanceAnalysisKit';
import fs from '@ohos.file.fs';
import mhgu from 'libmhgu.so';
import { BusinessError } from '@kit.BasicServicesKit';

// AES-256-GCM 用 cryptoFramework（纯软件）：这台设备的 HUKS 服务对 AES-GCM session
// 恒报 401 Invalid parameters（探针 15 轮：generateKeyItem ok 但 initSession 四种参数
// 组合全 401，删钥重生成也一样；XTH 同参数实现同样不可用）。cryptoFramework 的
// createRandom 在同文件已验证可用。密钥导出存 <MHGU_HOME>/mhgu_cloud.key。
const SECLOG = (m: string): void => {
  hilog.info(0x0000, 'SEC', '%{public}s', m);
  try {
    const home: string = mhgu.getEnv('MHGU_HOME');
    if (!home || home.length === 0) return;
    const f = fs.openSync(home + '/mhgu_sec.log', fs.OpenMode.READ_WRITE | fs.OpenMode.CREATE | fs.OpenMode.APPEND);
    fs.writeSync(f.fd, '[' + new Date().toLocaleString() + '] ' + m + '\n');
    fs.closeSync(f.fd);
  } catch (e0) { /* 日志写不进去不碍事 */ }
};
const SECERR = (step: string, e: Object): void => {
  const be = e as BusinessError;
  SECLOG(`${step} FAIL code=${be.code} msg=${be.message ?? ''}`);
};
const B64: util.Base64Helper = new util.Base64Helper();
const ENCODER: util.TextEncoder = new util.TextEncoder();
const DECODER: util.TextDecoder = new util.TextDecoder();
const AE_TAG_BYTES: number = 16;
const KEY_FILE: string = 'mhgu_cloud.key';

function homeDir(): string {
  const h: string = mhgu.getEnv('MHGU_HOME');
  return h && h.length > 0 ? h : '';
}

// 密钥材料：32 字节随机数，存 base64 于配置目录（首次生成）
async function keyMaterial(): Promise<Uint8Array> {
  const file: string = homeDir() + '/' + KEY_FILE;
  try {
    const raw: Uint8Array = B64.decodeSync(fs.readTextSync(file).trim());
    if (raw.length === 32) {
      SECLOG('key material loaded from file');
      return raw;
    }
    SECLOG('key file has wrong length, regenerating');
  } catch (e) {
    SECLOG('no key file yet, generating');
  }
  const gen: cryptoFramework.SymKeyGenerator = cryptoFramework.createSymKeyGenerator('AES256');
  const sk: cryptoFramework.SymKey = await gen.generateSymKey();
  const enc: cryptoFramework.DataBlob = sk.getEncoded();
  const kf = fs.openSync(file, fs.OpenMode.READ_WRITE | fs.OpenMode.CREATE | fs.OpenMode.TRUNC);
  fs.writeSync(kf.fd, B64.encodeToStringSync(enc.data));
  fs.closeSync(kf.fd);
  SECLOG('new key material generated and saved');
  return enc.data;
}

async function cipherKey(raw: Uint8Array): Promise<cryptoFramework.SymKey> {
  const gen: cryptoFramework.SymKeyGenerator = cryptoFramework.createSymKeyGenerator('AES256');
  return await gen.convertKey({ data: raw });
}

function gcmParams(iv: Uint8Array, tag?: Uint8Array): cryptoFramework.GcmParamsSpec {
  return {
    iv: { data: iv },
    aad: { data: new Uint8Array(0) },
    authTag: { data: tag === undefined ? new Uint8Array(AE_TAG_BYTES) : tag },
    algName: 'GcmParamsSpec'
  };
}

export async function encryptSecret(plain: string): Promise<string> {
  if (plain.length === 0) return '';
  try {
    const key: cryptoFramework.SymKey = await cipherKey(await keyMaterial());
    const iv: Uint8Array = cryptoFramework.createRandom().generateRandomSync(12).data;
    const cipher: cryptoFramework.Cipher = cryptoFramework.createCipher('AES256|GCM|NoPadding');
    await cipher.init(cryptoFramework.CryptoMode.ENCRYPT_MODE, key, gcmParams(iv));
    const part: cryptoFramework.DataBlob | null = await cipher.update({ data: ENCODER.encodeInto(plain) });
    const fin: cryptoFramework.DataBlob | null = await cipher.doFinal({ data: new Uint8Array(0) });
    if (fin === null || fin.data === null || fin.data.length !== AE_TAG_BYTES) {
      SECLOG(`encrypt finish problem (fin null=${fin === null})`);
      return '';
    }
    const tag: Uint8Array = fin.data;
    if (tag.length !== AE_TAG_BYTES) {
      SECLOG(`authTag len ${tag.length} != 16`);
      return '';
    }
    const sealed: Uint8Array = new Uint8Array(part.data.length + tag.length);
    sealed.set(part.data, 0);
    sealed.set(tag, part.data.length);
    SECLOG(`encrypt ok (${plain.length}ch -> ${sealed.length}B)`);
    return B64.encodeToStringSync(iv) + '.' + B64.encodeToStringSync(sealed);
  } catch (e) {
    SECERR('encrypt', e);
    return '';
  }
}

// 解密结果带原因：null = 本来就没存；ok=false 说明密钥/密文有问题（要让玩家知道，别静默当空密码）
export interface DecryptResult {
  ok: boolean;
  value: string;
  reason: string;
}

export async function decryptSecretEx(stored: string): Promise<DecryptResult> {
  if (stored.length === 0) return { ok: true, value: '', reason: '' };
  try {
    const parts: string[] = stored.split('.');
    if (parts.length !== 2) return { ok: false, value: '', reason: '保存的密码格式不对' };
    const iv: Uint8Array = B64.decodeSync(parts[0]);
    const sealed: Uint8Array = B64.decodeSync(parts[1]);
    if (sealed.length <= AE_TAG_BYTES) return { ok: false, value: '', reason: '保存的密码不完整' };
    const cipherText: Uint8Array = sealed.subarray(0, sealed.length - AE_TAG_BYTES);
    const tag: Uint8Array = sealed.subarray(sealed.length - AE_TAG_BYTES);
    const key: cryptoFramework.SymKey = await cipherKey(await keyMaterial());
    const cipher: cryptoFramework.Cipher = cryptoFramework.createCipher('AES256|GCM|NoPadding');
    await cipher.init(cryptoFramework.CryptoMode.DECRYPT_MODE, key, gcmParams(iv, tag));
    // GCM 解密时 update 返回 null（输出全部延迟到 doFinal）——必须判空
    const part: cryptoFramework.DataBlob | null = await cipher.update({ data: cipherText });
    const fin: cryptoFramework.DataBlob | null = await cipher.doFinal({ data: new Uint8Array(0) });
    if (fin === null || fin.data === null) return { ok: false, value: '', reason: '解密输出为空（密文或密码不对）' };
    const partData: Uint8Array = part && part.data ? part.data : new Uint8Array(0);
    const out: Uint8Array = new Uint8Array(partData.length + fin.data.length);
    out.set(partData, 0);
    out.set(fin.data, partData.length);
    SECLOG('decrypt ok (' + out.length + 'B)');
    return { ok: true, value: DECODER.decodeToString(out), reason: '' };
  } catch (e) {
    SECERR('decrypt', e);
    // 密钥文件被删/清数据：玩家必须重新输入应用密码
    return { ok: false, value: '', reason: '本机密钥已失效（重装或清数据会这样），请重新输入应用密码' };
  }
}

export async function decryptSecret(stored: string): Promise<string> {
  const r: DecryptResult = await decryptSecretEx(stored);
  return r.ok ? r.value : '';
}
