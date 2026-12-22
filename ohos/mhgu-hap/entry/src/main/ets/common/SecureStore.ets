import huks from '@ohos.security.huks';
import { cryptoFramework } from '@kit.CryptoArchitectureKit';
import { util } from '@kit.ArkTS';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { BusinessError } from '@kit.BasicServicesKit';
import fs from '@ohos.file.fs';
import mhgu from 'libmhgu.so';

// 诊断探针：双写 hilog（内网 hdc 可读）+ <MHGU_HOME>/mhgu_sec.log（玩家文件管理器直接可见，
// 手机不在内网时用户把文件发回来即可）。2026-12-22 保存 Invalid parameters 定位用。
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
const g_handles: Record<string, number> = {};  // init 矩阵成功后：cur = 句柄，variant = 用的参数组合
const SECERR = (step: string, e: Object): void => {
  const be = e as BusinessError;
  SECLOG(`${step} FAIL code=${be.code} msg=${be.message ?? ''}`);
};

const KEY_ALIAS: string = 'relink.cloud.dav';
const AE_TAG_BYTES: number = 16;
const B64: util.Base64Helper = new util.Base64Helper();
const ENCODER: util.TextEncoder = new util.TextEncoder();
const DECODER: util.TextDecoder = new util.TextDecoder();

function param(tag: huks.HuksTag, value: number | Uint8Array): huks.HuksParam {
  const p: huks.HuksParam = { tag: tag, value: value };
  return p;
}

async function ensureKey(): Promise<void> {
  // isKeyItemExist 对"密钥不存在"在某些系统版本上抛 "The entity does not exist." 而不是返回 false：
  // 抛错按不存在处理（下面会生成），只有明确 true 才跳过。
  let exists: boolean = false;
  try {
    exists = await huks.isKeyItemExist(KEY_ALIAS, {});
    SECLOG(`isKeyItemExist=${exists}`);
  } catch (e) {
    exists = false;
    SECERR('isKeyItemExist', e);
  }
  if (exists) {
    return;
  }
  SECLOG('generating key...');
  await huks.generateKeyItem(KEY_ALIAS, {
    properties: [
      param(huks.HuksTag.HUKS_TAG_ALGORITHM, huks.HuksKeyAlg.HUKS_ALG_AES),
      param(huks.HuksTag.HUKS_TAG_KEY_SIZE, huks.HuksKeySize.HUKS_AES_KEY_SIZE_256),
      param(huks.HuksTag.HUKS_TAG_PURPOSE,
        huks.HuksKeyPurpose.HUKS_KEY_PURPOSE_ENCRYPT | huks.HuksKeyPurpose.HUKS_KEY_PURPOSE_DECRYPT),
      param(huks.HuksTag.HUKS_TAG_BLOCK_MODE, huks.HuksCipherMode.HUKS_MODE_GCM),
      param(huks.HuksTag.HUKS_TAG_PADDING, huks.HuksKeyPadding.HUKS_PADDING_NONE),
      param(huks.HuksTag.HUKS_TAG_KEY_STORAGE_FLAG, huks.HuksKeyStorageType.HUKS_STORAGE_PERSISTENT),
      param(huks.HuksTag.HUKS_TAG_AE_TAG_LEN, AE_TAG_BYTES)
    ]
  });
  SECLOG('generateKeyItem ok');
}

// variant：0 = 全参数；1 = 去 AE_TAG_LEN（它只属于密钥生成/finish，部分系统版本在 init 校验它报 401）；
// 2 = 再去 KEY_SIZE（对称密钥 session 参数可省）。真机探针显示 init 报 401，由调用方逐变体尝试。
function cipherOptions(iv: Uint8Array, data?: Uint8Array, variant: number = 0): huks.HuksOptions {
  // init 参数矩阵（探针：init 401 Invalid parameters，而 XTH 的原版参数在同机可用）：
  // 0 = XTH 原版（HUKS_TAG_IV + AE_TAG_LEN）；1 = NONCE 替代 IV；2 = 1 再去 AE_TAG_LEN；3 = 2 再去 KEY_SIZE。
  const ivTag: huks.HuksTag = variant === 0 ? huks.HuksTag.HUKS_TAG_IV : huks.HuksTag.HUKS_TAG_NONCE;
  const properties: huks.HuksParam[] = [
    param(huks.HuksTag.HUKS_TAG_ALGORITHM, huks.HuksKeyAlg.HUKS_ALG_AES)
  ];
  if (variant < 3) {
    properties.push(param(huks.HuksTag.HUKS_TAG_KEY_SIZE, huks.HuksKeySize.HUKS_AES_KEY_SIZE_256));
  }
  properties.push(param(huks.HuksTag.HUKS_TAG_PURPOSE,
    huks.HuksKeyPurpose.HUKS_KEY_PURPOSE_ENCRYPT | huks.HuksKeyPurpose.HUKS_KEY_PURPOSE_DECRYPT));
  properties.push(param(huks.HuksTag.HUKS_TAG_BLOCK_MODE, huks.HuksCipherMode.HUKS_MODE_GCM));
  properties.push(param(huks.HuksTag.HUKS_TAG_PADDING, huks.HuksKeyPadding.HUKS_PADDING_NONE));
  properties.push(param(ivTag, iv));
  if (variant < 2) {
    properties.push(param(huks.HuksTag.HUKS_TAG_AE_TAG_LEN, AE_TAG_BYTES));
  }
  const options: huks.HuksOptions = { properties };
  if (data !== undefined) {
    options.inData = data;
  }
  return options;
}

// 逐变体 init：首个成功的记入 g_handles 并返回 'ok'；全败返回 null（探针记录每个变体的错误码）。
async function initAnyVariant(iv: Uint8Array): Promise<string | null> {
  for (let v = 0; v < 4; v++) {
    try {
      const session = await huks.initSession(KEY_ALIAS, cipherOptions(iv, undefined, v));
      SECLOG(`init ok variant=${v} handle=${session.handle}`);
      g_handles['cur'] = session.handle;
      g_handles['variant'] = v;
      return 'ok';
    } catch (e) {
      SECERR(`init v=${v}`, e);
    }
  }
  return null;
}

function aeTagOf(result: huks.HuksReturnResult): Uint8Array | undefined {
  if (result.properties === undefined) {
    return undefined;
  }
  for (const item of result.properties) {
    if (item.tag === huks.HuksTag.HUKS_TAG_AE_TAG && item.value instanceof Uint8Array) {
      return item.value as Uint8Array;
    }
  }
  return undefined;
}

export async function encryptSecret(plain: string): Promise<string> {
  if (plain.length === 0) {
    return '';
  }
  await ensureKey();
  const iv: Uint8Array = cryptoFramework.createRandom().generateRandomSync(12).data;
  SECLOG(`encrypt iv.len=${iv.length}`);
  let started: string | null = await initAnyVariant(iv);
  if (started === null) {
    // 坏密钥自愈：删除 alias 的密钥重新生成，再试一轮矩阵
    SECLOG('all init variants failed; regenerating key');
    try { await huks.deleteKeyItem(KEY_ALIAS, {}); SECLOG('old key deleted'); } catch (e0) { SECERR('deleteKey', e0); }
    await ensureKey();
    started = await initAnyVariant(iv);
    if (started === null) {
      SECLOG('init failed after regeneration too');
      throw new Error('HUKS init 全部变体失败（见 mhgu_sec.log）');
    }
  }
  const variant: number = g_handles['variant'];
  try {
    await huks.updateSession(g_handles['cur'], cipherOptions(iv, undefined, variant));
    SECLOG('update ok');
  } catch (e) { SECERR('update', e); throw (e as Error); }
  let result: huks.HuksReturnResult;
  try {
    result = await huks.finishSession(g_handles['cur'], cipherOptions(iv, ENCODER.encodeInto(plain), variant));
    SECLOG('finish ok outLen=' + (result.outData ? result.outData.length : -1));
  } catch (e) { SECERR('finish', e); throw (e as Error); }
  const tag = aeTagOf(result);
  if (result.outData === undefined || tag === undefined || tag.length !== AE_TAG_BYTES) {
    SECLOG(`tag problem: out=${result.outData ? result.outData.length : 'undef'} tag=${tag ? tag.length : 'undef'}`);
    return '';
  }
  const sealed = new Uint8Array(result.outData.length + tag.length);
  sealed.set(result.outData);
  sealed.set(tag, result.outData.length);
  return B64.encodeToStringSync(iv) + '.' + B64.encodeToStringSync(sealed);
}

// 解密结果带原因：null = 本来就没存；'' 且 ok=false 说明密钥丢了/密文坏了（要让玩家知道，别静默当空密码）
export interface DecryptResult {
  ok: boolean;
  value: string;
  reason: string;
}

export async function decryptSecretEx(stored: string): Promise<DecryptResult> {
  if (stored.length === 0) return { ok: true, value: '', reason: '' };  // 本来就没存
  try {
    const parts: string[] = stored.split('.');
    if (parts.length !== 2) return { ok: false, value: '', reason: '保存的密码格式不对' };
    const iv: Uint8Array = B64.decodeSync(parts[0]);
    const sealed: Uint8Array = B64.decodeSync(parts[1]);
    if (sealed.length <= AE_TAG_BYTES) return { ok: false, value: '', reason: '保存的密码不完整' };
    const cipher: Uint8Array = sealed.subarray(0, sealed.length - AE_TAG_BYTES);
    const tag: Uint8Array = sealed.subarray(sealed.length - AE_TAG_BYTES);
    const startedD: string | null = await initAnyVariant(iv);
    if (startedD === null) return { ok: false, value: '', reason: 'HUKS init 全部变体失败（见 mhgu_sec.log）' };
    const handle: number = g_handles['cur'];
    const variant: number = g_handles['variant'];
    const options = cipherOptions(iv, undefined, variant);
    if (options.properties === undefined) options.properties = [];
    options.properties.push(param(huks.HuksTag.HUKS_TAG_AE_TAG, tag));
    options.inData = cipher;
    await huks.updateSession(handle, cipherOptions(iv, undefined, variant));
    const result = await huks.finishSession(handle, options);
    if (result.outData === undefined) return { ok: false, value: '', reason: '解出的内容为空' };
    return { ok: true, value: DECODER.decodeToString(result.outData), reason: '' };
  } catch (_error) {
    // 最可能：HUKS 密钥被系统清掉（恢复出厂/换机/清数据）。玩家必须重新输入应用密码。
    return { ok: false, value: '', reason: '本机密钥已失效（重装或恢复出厂会这样），请重新输入应用密码' };
  }
}

export async function decryptSecret(stored: string): Promise<string> {
  const r: DecryptResult = await decryptSecretEx(stored);
  return r.ok ? r.value : '';
}

