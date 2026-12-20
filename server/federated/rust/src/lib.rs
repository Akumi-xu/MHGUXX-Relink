// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

//! MHGU hub server — MHGF v3 core.
//!
//! The game-facing protocol is the same as `server/original/` (MHGS/MHGR, LIST/HOST/
//! JOIN/ATTACH, HUBS4, session codes, PRESENCE, TCP splice, UDP relay). This crate starts
//! with the v3 federation layer: identities, frames, HELLO3 transcript and origin-signed
//! advertisements. The asynchronous server is built on top.

pub mod identity;
pub mod federation;
pub mod players_db;
pub mod protocol;
pub mod server;
pub(crate) mod web;

pub use identity::Identity;

pub use server::{Config, Server};
