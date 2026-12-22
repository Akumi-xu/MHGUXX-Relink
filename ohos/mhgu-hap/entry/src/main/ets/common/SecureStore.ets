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

function cipherOptions(iv: Uint8Array, data?: Uint8Array): huks.HuksOptions {
  const properties: huks.HuksParam[] = [
    param(huks.HuksTag.HUKS_TAG_ALGORITHM, huks.HuksKeyAlg.HUKS_ALG_AES),
    param(huks.HuksTag.HUKS_TAG_KEY_SIZE, huks.HuksKeySize.HUKS_AES_KEY_SIZE_256),
    param(huks.HuksTag.HUKS_TAG_PURPOSE,
      huks.HuksKeyPurpose.HUKS_KEY_PURPOSE_ENCRYPT | huks.HuksKeyPurpose.HUKS_KEY_PURPOSE_DECRYPT),
    param(huks.HuksTag.HUKS_TAG_BLOCK_MODE, huks.HuksCipherMode.HUKS_MODE_GCM),
    param(huks.HuksTag.HUKS_TAG_PADDING, huks.HuksKeyPadding.HUKS_PADDING_NONE),
    // GCM 的 IV 参数是 HUKS_TAG_NONCE（HUKS_TAG_IV 是 CBC 等块的）：传错 tag = "Invalid parameters."
    param(huks.HuksTag.HUKS_TAG_NONCE, iv),
    param(huks.HuksTag.HUKS_TAG_AE_TAG_LEN, AE_TAG_BYTES)
  ];
  const options: huks.HuksOptions = { properties };
  if (data !== undefined) {
    options.inData = data;
  }
  return options;
}

// huks 的句柄在 init 后是 number；探针版辅助（诊断期临时）
const g_handles: Record<string, number> = {};
function session_handle_of(key: string): number {
  const h = g_handles[key];
  if (h === undefined) throw new Error('no handle');
  return h;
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
  let handleStr = '';
  try {
    const session = await huks.initSession(KEY_ALIAS, cipherOptions(iv));
    g_handles['cur'] = session.handle;
    SECLOG(`init ok handle=${session.handle}`);
  } catch (e) { SECERR('init', e); throw (e as Error); }
  try {
    await huks.updateSession(g_handles['cur'], cipherOptions(iv));
    SECLOG('update ok');
  } catch (e) { SECERR('update', e); throw (e as Error); }
  let result: huks.HuksReturnResult;
  try {
    result = await huks.finishSession(session_handle_of(handleStr), cipherOptions(iv, ENCODER.encodeInto(plain)));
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
    const options = cipherOptions(iv);
    if (options.properties === undefined) options.properties = [];
    options.properties.push(param(huks.HuksTag.HUKS_TAG_AE_TAG, tag));
    options.inData = cipher;
    const session = await huks.initSession(KEY_ALIAS, cipherOptions(iv));
    await huks.updateSession(session.handle, cipherOptions(iv));
    const result = await huks.finishSession(session.handle, options);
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

