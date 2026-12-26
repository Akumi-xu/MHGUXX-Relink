//! Equipment preset resolution, parameter schema validation, and C-ABI view compilation.

use alloc::{
    boxed::Box,
    collections::BTreeMap,
    ffi::CString,
    format,
    string::String,
    vec::Vec,
};
use core::ffi::{CStr, c_char};
use gu_bindings::equipment::{ParamField, ParamType, ParamValue, ParamView};

pub(crate) const MAX_PRESET_DEPTH: usize = 8;

#[derive(Clone, Debug, PartialEq, Eq)]
pub(crate) enum BindingRef {
    Template(String),
    Preset(String),
    /// Bare-string shorthand (`"mhgu:bladescale"` or `"my_preset"`): resolves to a
    /// preset if registered, otherwise to a matching template name.
    Auto(String),
}

#[derive(Clone, Debug, PartialEq)]
pub(crate) struct Binding {
    pub target_ref: BindingRef,
    pub params: serde_json::Map<String, serde_json::Value>,
}

#[derive(Default)]
pub(crate) struct PresetStore {
    presets: BTreeMap<String, Binding>,
}

fn merge_param_map(
    dst: &mut serde_json::Map<String, serde_json::Value>,
    src: &serde_json::Map<String, serde_json::Value>,
) {
    for (k, v) in src {
        if v.is_null() {
            dst.remove(k);
        } else {
            dst.insert(k.clone(), v.clone());
        }
    }
}

impl PresetStore {
    pub const fn new() -> Self {
        Self {
            presets: BTreeMap::new(),
        }
    }

    pub fn insert(&mut self, name: String, preset: Binding) -> Result<bool, String> {
        if let Some(existing) = self.presets.get(&name) {
            if *existing == preset {
                return Ok(false);
            }
            return Err(format!("Conflicting duplicate effect preset {name:?}"));
        }
        self.presets.insert(name, preset);
        Ok(true)
    }

    #[allow(dead_code)]
    pub fn contains(&self, name: &str) -> bool {
        self.presets.contains_key(name)
    }

    /// Resolve a binding's preset chain into `(template_name, merged_params)`.
    /// Returns `Ok(None)` if any preset in the chain is not yet registered.
    #[cfg(test)]
    pub fn resolve(
        &self,
        binding: &Binding,
    ) -> Result<Option<(String, serde_json::Map<String, serde_json::Value>)>, String> {
        self.resolve_with_templates(binding, |_| false)
    }

    /// Resolve a binding's preset/auto chain into `(template_name, merged_params)`
    /// while consulting `has_template` for bare-string [`BindingRef::Auto`] refs.
    pub fn resolve_with_templates(
        &self,
        binding: &Binding,
        has_template: impl Fn(&str) -> bool,
    ) -> Result<Option<(String, serde_json::Map<String, serde_json::Value>)>, String> {
        let mut chain: Vec<(&str, &Binding)> = Vec::new();
        let mut current = &binding.target_ref;
        let template_name = loop {
            match current {
                BindingRef::Template(tpl) => break tpl.clone(),
                BindingRef::Preset(name) => {
                    if chain.len() >= MAX_PRESET_DEPTH {
                        return Err(format!(
                            "Effect preset chain exceeds max depth {MAX_PRESET_DEPTH} at {name:?}"
                        ));
                    }
                    if chain.iter().any(|(seen, _)| *seen == name.as_str()) {
                        return Err(format!("Cyclic effect preset reference involving {name:?}"));
                    }
                    let Some(preset) = self.presets.get(name.as_str()) else {
                        return Ok(None);
                    };
                    chain.push((name.as_str(), preset));
                    current = &preset.target_ref;
                }
                BindingRef::Auto(name) => {
                    if let Some(preset) = self.presets.get(name.as_str()) {
                        if chain.len() >= MAX_PRESET_DEPTH {
                            return Err(format!(
                                "Effect preset chain exceeds max depth {MAX_PRESET_DEPTH} at {name:?}"
                            ));
                        }
                        if chain.iter().any(|(seen, _)| *seen == name.as_str()) {
                            return Err(format!("Cyclic effect preset reference involving {name:?}"));
                        }
                        chain.push((name.as_str(), preset));
                        current = &preset.target_ref;
                    } else if has_template(name.as_str()) {
                        break name.clone();
                    } else {
                        return Ok(None);
                    }
                }
            }
        };

        let mut merged = serde_json::Map::new();
        for &(_, preset) in chain.iter().rev() {
            merge_param_map(&mut merged, &preset.params);
        }
        merge_param_map(&mut merged, &binding.params);
        Ok(Some((template_name, merged)))
    }
}

pub(crate) struct CompiledParams {
    _cstrings: Vec<CString>,
    _int_arrays: Vec<Box<[i32]>>,
    _float_arrays: Vec<Box<[f32]>>,
    _str_arrays: Vec<Box<[*const c_char]>>,
    _byte_arrays: Vec<Box<[u8]>>,
    raw_json: Vec<u8>,
    values: Vec<ParamValue>,
}

impl CompiledParams {
    pub fn as_param_view(&self) -> ParamView {
        ParamView {
            values: if self.values.is_empty() {
                core::ptr::null()
            } else {
                self.values.as_ptr()
            },
            count: self.values.len(),
            raw_json_ptr: if self.raw_json.is_empty() {
                core::ptr::null()
            } else {
                self.raw_json.as_ptr()
            },
            raw_json_len: self.raw_json.len(),
        }
    }
}

fn empty_param_value(name: *const c_char, ty: ParamType) -> ParamValue {
    ParamValue {
        name,
        ty,
        present: false,
        _pad: [0; 2],
        bool_val: false,
        _pad2: [0; 3],
        int_val: 0,
        float_val: 0.0,
        str_val: core::ptr::null(),
        ptr: core::ptr::null(),
        len: 0,
    }
}

fn validate_resource_path(raw: &str, field_name: &str) -> Result<CString, String> {
    if raw.is_empty() || raw.len() >= 128 || !raw.is_ascii() {
        return Err(format!(
            "Invalid ASCII resource path {raw:?} for parameter {field_name:?}"
        ));
    }
    CString::new(raw)
        .map_err(|_| format!("NUL byte in resource path {raw:?} for parameter {field_name:?}"))
}

pub(crate) fn validate_and_compile_params(
    fields: &[ParamField],
    allow_unknown: bool,
    params: &serde_json::Map<String, serde_json::Value>,
) -> Result<CompiledParams, String> {
    let mut field_names = Vec::with_capacity(fields.len());
    for field in fields {
        if field.name.is_null() {
            return Err(String::from("Effect template schema contains a null field name"));
        }
        let name = unsafe { CStr::from_ptr(field.name) }
            .to_str()
            .map_err(|_| String::from("Effect template schema field name is not valid UTF-8"))?;
        if name.is_empty() {
            return Err(String::from("Effect template schema contains an empty field name"));
        }
        if field_names.contains(&name) {
            return Err(format!("Duplicate schema field {name:?}"));
        }
        field_names.push(name);
    }

    if !allow_unknown {
        for key in params.keys() {
            if !field_names.contains(&key.as_str()) {
                return Err(format!("Unknown parameter {key:?}"));
            }
        }
    }

    let mut cstrings = Vec::new();
    let mut int_arrays = Vec::new();
    let mut float_arrays = Vec::new();
    let mut str_arrays = Vec::new();
    let mut byte_arrays = Vec::new();
    let mut values = Vec::with_capacity(fields.len());

    for (field, &field_name) in fields.iter().zip(field_names.iter()) {
        let mut entry = empty_param_value(field.name, field.ty);
        let Some(raw_val) = params.get(field_name) else {
            if field.required {
                return Err(format!("Missing required parameter {field_name:?}"));
            }
            if field.has_default {
                match field.ty {
                    ParamType::Bool => {
                        entry.present = true;
                        entry.bool_val = field.default_bool;
                    }
                    ParamType::Int => {
                        entry.present = true;
                        entry.int_val = field.default_i64;
                    }
                    ParamType::Float => {
                        entry.present = true;
                        entry.float_val = field.default_f32;
                    }
                    ParamType::Str | ParamType::ResourcePath => {
                        if !field.default_str.is_null() {
                            entry.present = true;
                            entry.str_val = field.default_str;
                        }
                    }
                    ParamType::IntArray
                    | ParamType::FloatArray
                    | ParamType::StrArray
                    | ParamType::RawJson => {}
                }
            }
            values.push(entry);
            continue;
        };

        entry.present = true;
        match field.ty {
            ParamType::Bool => {
                entry.bool_val = raw_val
                    .as_bool()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be a boolean"))?;
            }
            ParamType::Int => {
                let v = raw_val
                    .as_i64()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be an integer"))?;
                if field.has_min && v < field.min_i64 {
                    return Err(format!(
                        "Parameter {field_name:?} value {v} < min {}",
                        field.min_i64
                    ));
                }
                if field.has_max && v > field.max_i64 {
                    return Err(format!(
                        "Parameter {field_name:?} value {v} > max {}",
                        field.max_i64
                    ));
                }
                entry.int_val = v;
            }
            ParamType::Float => {
                let num = raw_val
                    .as_f64()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be a number"))?;
                let v = num as f32;
                if !num.is_finite() || !v.is_finite() {
                    return Err(format!("Parameter {field_name:?} must be a finite float"));
                }
                if field.has_min && v < field.min_f32 {
                    return Err(format!(
                        "Parameter {field_name:?} value {v} < min {}",
                        field.min_f32
                    ));
                }
                if field.has_max && v > field.max_f32 {
                    return Err(format!(
                        "Parameter {field_name:?} value {v} > max {}",
                        field.max_f32
                    ));
                }
                entry.float_val = v;
            }
            ParamType::Str => {
                let s = raw_val
                    .as_str()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be a string"))?;
                let c = CString::new(s)
                    .map_err(|_| format!("NUL byte in string parameter {field_name:?}"))?;
                entry.str_val = c.as_ptr();
                cstrings.push(c);
            }
            ParamType::ResourcePath => {
                let s = raw_val
                    .as_str()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be a resource path string"))?;
                let c = validate_resource_path(s, field_name)?;
                entry.str_val = c.as_ptr();
                cstrings.push(c);
            }
            ParamType::IntArray => {
                let arr = raw_val
                    .as_array()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be an integer array"))?;
                let mut out = Vec::with_capacity(arr.len());
                for item in arr {
                    let n = item
                        .as_i64()
                        .and_then(|v| i32::try_from(v).ok())
                        .ok_or_else(|| {
                            format!("Parameter {field_name:?} contains non-i32 array element")
                        })?;
                    out.push(n);
                }
                let boxed = out.into_boxed_slice();
                entry.len = boxed.len();
                entry.ptr = if boxed.is_empty() {
                    core::ptr::null()
                } else {
                    boxed.as_ptr().cast()
                };
                int_arrays.push(boxed);
            }
            ParamType::FloatArray => {
                let arr = raw_val
                    .as_array()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be a float array"))?;
                let mut out = Vec::with_capacity(arr.len());
                for item in arr {
                    let num = item.as_f64().ok_or_else(|| {
                        format!("Parameter {field_name:?} contains non-numeric array element")
                    })?;
                    let v = num as f32;
                    if !num.is_finite() || !v.is_finite() {
                        return Err(format!(
                            "Parameter {field_name:?} contains non-finite float element"
                        ));
                    }
                    out.push(v);
                }
                let boxed = out.into_boxed_slice();
                entry.len = boxed.len();
                entry.ptr = if boxed.is_empty() {
                    core::ptr::null()
                } else {
                    boxed.as_ptr().cast()
                };
                float_arrays.push(boxed);
            }
            ParamType::StrArray => {
                let arr = raw_val
                    .as_array()
                    .ok_or_else(|| format!("Parameter {field_name:?} must be a string array"))?;
                let mut ptrs = Vec::with_capacity(arr.len());
                for item in arr {
                    let s = item.as_str().ok_or_else(|| {
                        format!("Parameter {field_name:?} contains non-string array element")
                    })?;
                    let c = CString::new(s).map_err(|_| {
                        format!("NUL byte in string array parameter {field_name:?}")
                    })?;
                    ptrs.push(c.as_ptr());
                    cstrings.push(c);
                }
                let boxed = ptrs.into_boxed_slice();
                entry.len = boxed.len();
                entry.ptr = if boxed.is_empty() {
                    core::ptr::null()
                } else {
                    boxed.as_ptr().cast()
                };
                str_arrays.push(boxed);
            }
            ParamType::RawJson => {
                let encoded = serde_json::to_vec(raw_val).map_err(|e| {
                    format!("Failed serializing RawJson parameter {field_name:?}: {e}")
                })?;
                let boxed = encoded.into_boxed_slice();
                entry.len = boxed.len();
                entry.ptr = if boxed.is_empty() {
                    core::ptr::null()
                } else {
                    boxed.as_ptr().cast()
                };
                byte_arrays.push(boxed);
            }
        }
        values.push(entry);
    }

    let raw_json = serde_json::to_vec(params)
        .map_err(|e| format!("Failed serializing effect params object: {e}"))?;

    Ok(CompiledParams {
        _cstrings: cstrings,
        _int_arrays: int_arrays,
        _float_arrays: float_arrays,
        _str_arrays: str_arrays,
        _byte_arrays: byte_arrays,
        raw_json,
        values,
    })
}
