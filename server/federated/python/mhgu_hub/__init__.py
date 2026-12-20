# SPDX-License-Identifier: MulanPSL-2.0
# Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

"""MHGU hub server (Python + MHGF federation)."""

from .config import Config, Peer, Settings
from .server import Server

__all__ = ["Config", "Peer", "Server", "Settings"]
__version__ = "0.2.0"
