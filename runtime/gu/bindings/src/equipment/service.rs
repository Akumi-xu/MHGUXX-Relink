//! One game-thread service for equipment and its two template namespaces.
use super::{
    EquipmentSlot, EquipmentTarget, EquipmentView, InstanceHandle, RegisterError, TemplateId,
};
use crate::{
    amulet, armor,
    equipment::{
        effects::{EffectTemplate, StateProviderFn},
        traits::TraitTemplate,
    },
    service,
    weapon::catalogue,
};
use core::{
    ffi::{CStr, c_char},
    marker::PhantomData,
    mem::MaybeUninit,
};

const SERVICE: service::Endpoint<ServiceV1> =
    service::Endpoint::new(c"mhgu::EquipmentManagerV1", *b"EQM1");

#[doc(hidden)]
#[repr(C)]
pub struct TemplateService<T> {
    pub register_template: unsafe extern "C" fn(*const T, *mut u32) -> i32,
    pub resolve_for_actor: unsafe extern "C" fn(u32, u32) -> InstanceHandle,
    pub resolve_for_target: unsafe extern "C" fn(EquipmentTarget, u32) -> InstanceHandle,
    pub attach_json:
        unsafe extern "C" fn(EquipmentTarget, *const c_char, *const u8, usize, bool) -> i32,
    pub register_preset_json:
        unsafe extern "C" fn(*const c_char, *const c_char, *const u8, usize, bool) -> i32,
}

#[doc(hidden)]
#[repr(C)]
pub struct ServiceV1 {
    pub weapons: catalogue::Service,
    pub armor: &'static armor::Service,
    pub amulets: &'static amulet::Service,
    pub slot: unsafe extern "C" fn(u32, EquipmentSlot, bool, *mut EquipmentView) -> bool,
    pub record: unsafe extern "C" fn(u32, *mut EquipmentView) -> bool,
    pub effects: TemplateService<EffectTemplate>,
    pub traits: TemplateService<TraitTemplate>,
    pub bind_state_provider: unsafe extern "C" fn(u16, StateProviderFn) -> i32,
}

#[repr(C)]
struct LegacyEffects {
    pub register_template: unsafe extern "C" fn(*const EffectTemplate, *mut u32) -> i32,
    pub bind_state_provider: unsafe extern "C" fn(u16, StateProviderFn) -> i32,
    pub resolve_for_actor: unsafe extern "C" fn(u32, u32) -> InstanceHandle,
    pub resolve_for_target: unsafe extern "C" fn(EquipmentTarget, u32) -> InstanceHandle,
    pub attach_json:
        unsafe extern "C" fn(EquipmentTarget, *const c_char, *const u8, usize, bool) -> i32,
    pub register_preset_json:
        unsafe extern "C" fn(*const c_char, *const c_char, *const u8, usize, bool) -> i32,
}

/// # Safety
/// Install the equipment manager on the game thread.
pub unsafe fn publish(api: &'static ServiceV1) -> bool {
    if !unsafe { SERVICE.publish(api) } { return false; }
    let effects = alloc::boxed::Box::leak(alloc::boxed::Box::new(LegacyEffects {
        register_template: api.effects.register_template,
        bind_state_provider: api.bind_state_provider,
        resolve_for_actor: weapon_effect,
        resolve_for_target: api.effects.resolve_for_target,
        attach_json: api.effects.attach_json,
        register_preset_json: api.effects.register_preset_json,
    }));
    unsafe {
        crate::weapon::native::publish(api.weapons.native);
        armor::publish(api.armor);
        amulet::publish(api.amulets);
        service::Endpoint::new(c"mhgu::EquipmentEffectV1", *b"EEF1").publish(effects);
        service::Endpoint::new(c"mhgu::EquipmentTraitV1", *b"ETR1").publish(&api.traits);
    }
    true
}

// EEF1 promised a weapon-only lookup. EQM1 also searches visible armor.
#[cfg(all(target_arch = "arm", target_endian = "little"))]
unsafe extern "C" fn weapon_effect(actor: u32, id: u32) -> super::InstanceHandle {
    use super::{EquipmentManager, EquipmentSlot, TemplateId};
    let Some(manager) = EquipmentManager::current() else {
        return 0;
    };
    let Some(view) = (unsafe { manager.displayed(actor, EquipmentSlot::Weapon) }) else {
        return 0;
    };
    view.target()
        .and_then(|target| manager.effects().resolve_for_target(target, TemplateId(id)))
        .unwrap_or(0)
}

/// On the GU game thread, resolve equipment once and reuse it for every binding.
#[derive(Clone, Copy)]
pub struct EquipmentManager(&'static ServiceV1, PhantomData<*const ()>);

impl EquipmentManager {
    pub fn current() -> Option<Self> {
        unsafe { SERVICE.find_on_game_thread() }.map(|api| Self(api, PhantomData))
    }

    pub fn weapons(self) -> catalogue::Weapons {
        catalogue::Weapons::new(&self.0.weapons)
    }

    pub fn armor(self) -> armor::ArmorRegistry {
        armor::ArmorRegistry::new(self.0.armor)
    }

    pub fn amulets(self) -> amulet::AmuletRegistry {
        amulet::AmuletRegistry::new(self.0.amulets)
    }

    /// Read the item worn in a slot. Armor uses the actual series.
    ///
    /// # Safety
    /// The actor must be a live hunter on the game thread.
    pub unsafe fn equipped(self, actor: u32, slot: EquipmentSlot) -> Option<EquipmentView> {
        unsafe { self.slot(actor, slot, false) }
    }

    /// Resolve a displayed slot, including previews and armor transmog.
    ///
    /// # Safety
    /// The actor must be a live hunter on the game thread.
    pub unsafe fn displayed(self, actor: u32, slot: EquipmentSlot) -> Option<EquipmentView> {
        unsafe { self.slot(actor, slot, true) }
    }

    unsafe fn slot(
        self,
        actor: u32,
        slot: EquipmentSlot,
        displayed: bool,
    ) -> Option<EquipmentView> {
        let mut view = MaybeUninit::uninit();
        unsafe {
            (self.0.slot)(actor, slot, displayed, view.as_mut_ptr()).then(|| view.assume_init())
        }
    }

    /// Resolve a record with its own equipment category and actual series.
    ///
    /// # Safety
    /// The argument must point to a live 44-byte GU equipment record.
    pub unsafe fn record(self, record: u32) -> Option<EquipmentView> {
        let mut view = MaybeUninit::uninit();
        unsafe { (self.0.record)(record, view.as_mut_ptr()).then(|| view.assume_init()) }
    }

    pub fn effects(self) -> Templates<EffectTemplate> {
        Templates(&self.0.effects, self)
    }

    pub fn traits(self) -> Templates<TraitTemplate> {
        Templates(&self.0.traits, self)
    }
}

/// A typed template namespace on the game thread. Each namespace has its own
/// template IDs, preset names and callbacks.
pub struct Templates<T: 'static>(&'static TemplateService<T>, EquipmentManager);

impl<T> Copy for Templates<T> {}
impl<T> Clone for Templates<T> {
    fn clone(&self) -> Self {
        *self
    }
}

fn registered(code: i32) -> Result<(), RegisterError> {
    match code {
        0 => Ok(()),
        1 => Err(RegisterError::Conflict),
        3 => Err(RegisterError::NotFound),
        _ => Err(RegisterError::Invalid),
    }
}

impl Templates<EffectTemplate> {
    #[deprecated(note = "Use EquipmentManager::current()?.effects()")]
    pub fn current() -> Option<Self> {
        Some(EquipmentManager::current()?.effects())
    }

    pub fn bind_state_provider(
        &self,
        weapon_id: u16,
        provider: StateProviderFn,
    ) -> Result<(), RegisterError> {
        let manager = self.1;
        registered(unsafe { (manager.0.bind_state_provider)(weapon_id, provider) })
    }
}

impl Templates<TraitTemplate> {
    #[deprecated(note = "Use EquipmentManager::current()?.traits()")]
    pub fn current() -> Option<Self> {
        Some(EquipmentManager::current()?.traits())
    }
}

impl<T> Templates<T> {
    pub fn register_template(&self, template: &'static T) -> Result<TemplateId, RegisterError> {
        let mut raw = 0;
        registered(unsafe { (self.0.register_template)(template, &mut raw) })?;
        TemplateId::new(raw).ok_or(RegisterError::Invalid)
    }

    /// Search the displayed equipment for effects and the actual equipment for traits.
    ///
    /// # Safety
    /// The actor must be a live GU hunter on the game thread.
    pub unsafe fn resolve_for_actor(
        &self,
        actor: u32,
        template: TemplateId,
    ) -> Option<InstanceHandle> {
        let handle = unsafe { (self.0.resolve_for_actor)(actor, template.get()) };
        (handle != 0).then_some(handle)
    }

    pub fn resolve_for_target(
        &self,
        target: EquipmentTarget,
        template: TemplateId,
    ) -> Option<InstanceHandle> {
        let handle = unsafe { (self.0.resolve_for_target)(target, template.get()) };
        (handle != 0).then_some(handle)
    }

    pub fn attach_json(
        &self,
        target: EquipmentTarget,
        template_or_preset: &CStr,
        params_json: &[u8],
        is_preset: bool,
    ) -> Result<(), RegisterError> {
        registered(unsafe {
            (self.0.attach_json)(
                target,
                template_or_preset.as_ptr(),
                params_json.as_ptr(),
                params_json.len(),
                is_preset,
            )
        })
    }

    pub fn register_preset_json(
        &self,
        preset_name: &CStr,
        template_or_preset: &CStr,
        params_json: &[u8],
        is_preset: bool,
    ) -> Result<(), RegisterError> {
        registered(unsafe {
            (self.0.register_preset_json)(
                preset_name.as_ptr(),
                template_or_preset.as_ptr(),
                params_json.as_ptr(),
                params_json.len(),
                is_preset,
            )
        })
    }
}
