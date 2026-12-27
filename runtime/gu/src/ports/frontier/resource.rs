//! Archive routes for converted weapon resources.

use core::ffi::CStr;
use gu_bindings::archive::{self, Route};

pub fn bind_weapon_archive(namespace: &'static CStr, archive: &'static CStr) -> bool {
    archive::bind(Route {
        namespace,
        archive,
        dependency: Some(c"arc\\frontier\\common"),
    })
}
