// SPDX-License-Identifier: MulanPSL-2.0
// Federation code Copyright (c) 2026 MEKCCK / MHRelink; based on the original hub server, Copyright (c) 2026 Rokk; its MIT notice is in the repository's THIRD_PARTY_NOTICES.

use std::time::{Duration, SystemTime, UNIX_EPOCH};

use mhgu_hub::federation::{control_connect, Fed, Peer};
use mhgu_hub::players_db::PlayerDB;
use mhgu_hub::protocol as p;
use mhgu_hub::{Config, Identity, Server};
use tokio::io::{AsyncRead, AsyncReadExt, AsyncWriteExt};
use tokio::net::TcpStream;

fn frame(t: u8, parts: &[&[u8]]) -> Vec<u8> {
    let mut out = Vec::new();
    let n = 1 + parts.iter().map(|x| x.len()).sum::<usize>();
    out.extend_from_slice(&(n as u32).to_le_bytes());
    out.push(t);
    for x in parts {
        out.extend_from_slice(x);
    }
    out
}

async fn read_frame<S: AsyncRead + Unpin>(s: &mut S) -> (u8, Vec<u8>) {
    let mut h = [0u8; 4];
    s.read_exact(&mut h).await.unwrap();
    let n = u32::from_le_bytes(h) as usize;
    let mut b = vec![0u8; n];
    s.read_exact(&mut b).await.unwrap();
    (b[0], b[1..].to_vec())
}

fn header(link_proto: u16, room: u8) -> Vec<u8> {
    let mut h = vec![0u8; p::HEADER_SIZE];
    h[..4].copy_from_slice(b"MHGS");
    h[4..6].copy_from_slice(&p::SERVER_PROTO.to_le_bytes());
    h[6..8].copy_from_slice(&link_proto.to_le_bytes());
    for b in &mut h[8..24] {
        *b = room;
    }
    h
}

fn info(session: u8) -> [u8; p::NETINFO_SIZE] {
    let mut i = [0u8; p::NETINFO_SIZE];
    i[p::NI_NET_TYPE] = 2;
    i[p::NI_SSID] = 10;
    i[p::NI_NODE_MAX] = 4;
    i[p::NI_NODE_COUNT] = 1;
    i[p::NI_SESSION_ID] = session;
    i[p::NI_BSSID..p::NI_BSSID + 6].fill(session);
    i
}

fn mod_list(names: &[&str]) -> Vec<u8> {
    let mut out = vec![1, 0];
    for v in [names.len() as u16, names.len() as u16, 0, 0] {
        out.extend_from_slice(&v.to_le_bytes());
    }
    for name in names {
        out.push(name.len() as u8);
        out.extend_from_slice(name.as_bytes());
    }
    out
}

fn mods_field(m: &[u8]) -> Vec<u8> {
    let mut out = (m.len() as u16).to_le_bytes().to_vec();
    out.extend_from_slice(m);
    out
}

fn base() -> Config {
    Config {
        addr: "127.0.0.1:0".into(),
        control: "127.0.0.1:0".into(),
        identity_file: String::new(),
        web: String::new(),
        federation_state: "none".into(),
        player_db: String::new(),
        ..Config::default()
    }
}

fn allowed() -> Config {
    Config { allow: vec!["*".into()], ..base() }
}

fn peer_to(server: &Server, name: &str) -> Peer {
    Peer {
        addr: server.addr().to_string(),
        id: server.identity().id.clone(),
        name: name.into(),
        control: server.control_addr().to_string(),
    }
}

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

fn temp_db(tag: &str) -> String {
    let nanos = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_nanos();
    std::env::temp_dir()
        .join(format!("mhgu-v35-{tag}-{}-{nanos}.db", std::process::id()))
        .to_string_lossy()
        .into_owned()
}

fn remove_db(path: &str) {
    let _ = std::fs::remove_file(path);
    let _ = std::fs::remove_file(format!("{path}-wal"));
    let _ = std::fs::remove_file(format!("{path}-shm"));
}

async fn host_with_mods(server: &Server, mods: &[u8]) -> (TcpStream, u64) {
    let mut c = TcpStream::connect(server.addr()).await.unwrap();
    let mut body = Vec::new();
    body.extend_from_slice(&info(21));
    body.extend_from_slice(&[0u8; p::CODE_LEN]);
    body.extend_from_slice(&(mods.len() as u16).to_le_bytes());
    body.extend_from_slice(mods);
    c.write_all(&frame(p::T_HOST, &[&header(p::PROTO_MODS, 0), &body])).await.unwrap();
    let (t, payload) = read_frame(&mut c).await;
    assert_eq!(t, p::T_HOSTED, "HOST failed");
    assert_eq!(payload.get(8), Some(&p::HOSTED_MODS), "protocol 5 HOSTED carries the mod flag");
    (c, u64::from_le_bytes(payload[..8].try_into().unwrap()))
}

async fn host_plain(server: &Server) -> TcpStream {
    let mut c = TcpStream::connect(server.addr()).await.unwrap();
    c.write_all(&frame(p::T_HOST, &[&header(4, 0), &info(7)])).await.unwrap();
    let (t, _) = read_frame(&mut c).await;
    assert_eq!(t, p::T_HOSTED);
    c
}

async fn send_presence(server: &Server, secret: u8) {
    let mut c = TcpStream::connect(server.addr()).await.unwrap();
    let mut body = Vec::new();
    body.extend_from_slice(&[secret; 32]);
    body.push(0);
    body.extend_from_slice(&[0u8; p::CODE_LEN]);
    body.push(0);
    body.push(6);
    body.extend_from_slice(b"hunter");
    body.push(0);
    c.write_all(&frame(p::T_PRESENCE, &[&header(4, 0), &body])).await.unwrap();
    let (t, _) = read_frame(&mut c).await;
    assert_eq!(t, p::T_FRIENDS);
}

#[tokio::test]
async fn control_connection_serves_many_requests() {
    let b = Server::bind(allowed()).await.unwrap();
    let id = Identity::generate();
    let fed = Fed::new(
        vec![peer_to(&b, "B")],
        vec![],
        false,
        "A".into(),
        String::new(),
        String::new(),
        String::new(),
        &id,
    ).unwrap();
    let (mut tls, _) = control_connect(&fed, &id, 0).await.unwrap();
    let mut req = vec![0u8; 16];
    req.extend_from_slice(&4u16.to_le_bytes());
    for _ in 0..2 {
        tls.write_all(&frame(p::T_FED_LIST, &[&req])).await.unwrap();
        let (t, payload) = read_frame(&mut tls).await;
        assert!(t == p::T_FED_HUBS35 || t == p::T_FED_HUBS3, "unexpected answer {t}");
        let hubs = if t == p::T_FED_HUBS35 { p::parse_hubs35(&payload) } else { p::parse_hubs3(&payload) };
        assert!(hubs.is_empty());
    }
}

#[tokio::test]
async fn auto_mode_learns_inbound_peer() {
    let b = Server::bind(Config {
        allow: vec!["*".into()],
        auto: true,
        ..base()
    }).await.unwrap();
    let a = Server::bind(Config {
        peers: vec![peer_to(&b, "B")],
        ..base()
    }).await.unwrap();
    let deadline = tokio::time::Instant::now() + Duration::from_secs(3);
    let mut learned = false;
    while tokio::time::Instant::now() < deadline {
        if b.peer_views().await.iter().any(|p| p.addr == a.addr().to_string()) {
            learned = true;
            break;
        }
        tokio::time::sleep(Duration::from_millis(50)).await;
    }
    assert!(learned, "the auto seed did not learn the member that connected to it");
}

#[tokio::test]
async fn mod_list_crosses_federation() {
    let mods = b"\xde\xad\xbe\xef";
    let b = Server::bind(allowed()).await.unwrap();
    let a = Server::bind(Config {
        peers: vec![peer_to(&b, "B")],
        ..base()
    }).await.unwrap();
    let (_host, hub_id) = host_with_mods(&b, mods).await;

    let mut list = TcpStream::connect(a.addr()).await.unwrap();
    list.write_all(&frame(p::T_LIST, &[&header(p::PROTO_MODS, 0)])).await.unwrap();
    let (t, payload) = read_frame(&mut list).await;
    assert_eq!(t, p::T_HUBS5, "a protocol 5 search must get HUBS5");
    let count = u32::from_le_bytes(payload[..4].try_into().unwrap());
    assert_eq!(count, 1);
    let alias = u64::from_le_bytes(payload[4..12].try_into().unwrap());
    assert_ne!(alias, hub_id, "a remote hub is shown under its local alias");
    let proto = u16::from_le_bytes(payload[12..14].try_into().unwrap());
    assert_eq!(proto, p::PROTO_MODS);
    let at = 4 + 8 + 2 + p::CODE_LEN + p::NETINFO_SIZE;
    let n = u16::from_le_bytes(payload[at..at + 2].try_into().unwrap()) as usize;
    assert_eq!(&payload[at + 2..at + 2 + n], mods, "the host's mod list crossed the federation");
}

#[tokio::test]
async fn blocked_mod_host_is_refused_and_removal_is_accepted() {
    let b = Server::bind(allowed()).await.unwrap();
    for bad in ["0-mhgu-sdk", "1-frontier-weapons", "magnet-spike", "mod-depends-on-mhgu-sdk"] {
        let mut c = TcpStream::connect(b.addr()).await.unwrap();
        let mut body = info(7).to_vec();
        body.extend_from_slice(&[0u8; p::CODE_LEN]);
        body.extend_from_slice(&mods_field(&mod_list(&[bad])));
        c.write_all(&frame(p::T_HOST, &[&header(p::PROTO_MODS, 0), &body])).await.unwrap();
        let (t, payload) = read_frame(&mut c).await;
        assert_eq!(t, p::T_ERROR, "{bad} was not refused");
        assert_eq!(u32::from_le_bytes(payload[..4].try_into().unwrap()), p::ERR_MOD_BLOCKED);
    }
    // A clean host (with a harmless unrelated mod list) is accepted.
    let (mut host, _id) = host_with_mods(&b, &mod_list(&["HD Textures", "Another Mod"])).await;
    // Saying a blocked mod was loaded later closes the listing.
    host.write_all(&frame(p::T_MODS, &[&mods_field(&mod_list(&["mhgu-sdk"]))])).await.unwrap();
    let mut one = [0u8; 1];
    let closed = tokio::time::timeout(Duration::from_secs(2), host.read(&mut one)).await;
    assert!(matches!(closed, Err(_) | Ok(Ok(0)) | Ok(Err(_))), "blocked MODS left the listing open");
}

#[tokio::test]
async fn federated_join_rejects_banned_friend_code() {
    let secret = 0x44u8;
    let fc_hex = hex(&p::friend_id(&[secret; 32]));
    let b_db = temp_db("banjoin");
    {
        let db = PlayerDB::open(&b_db).unwrap();
        let now = p::now_unix() as i64;
        db.record(&fc_hex, "Cheater", "9.9.9.9", now);
        db.ban_friend(&fc_hex, "test", now);
    }
    let b = Server::bind(Config {
        allow: vec!["*".into()],
        player_db: b_db.clone(),
        ..base()
    }).await.unwrap();
    let a = Server::bind(Config {
        peers: vec![peer_to(&b, "B")],
        ..base()
    }).await.unwrap();
    let _host = host_plain(&b).await;

    let mut list = TcpStream::connect(a.addr()).await.unwrap();
    list.write_all(&frame(p::T_LIST, &[&header(4, 0)])).await.unwrap();
    let (t, payload) = read_frame(&mut list).await;
    assert_eq!(t, p::T_HUBS4);
    let alias = u64::from_le_bytes(payload[4..12].try_into().unwrap());

    send_presence(&a, secret).await;
    let mut player = TcpStream::connect(a.addr()).await.unwrap();
    player.write_all(&frame(p::T_JOIN, &[&header(4, 0), &alias.to_le_bytes()])).await.unwrap();
    let (t, payload) = read_frame(&mut player).await;
    assert_eq!(t, p::T_ERROR, "the banned join was not refused");
    assert_eq!(u32::from_le_bytes(payload[..4].try_into().unwrap()), p::ERR_BUSY);
    remove_db(&b_db);
}

#[tokio::test]
async fn data_sync_pulls_player_observations() {
    let remote_fc = hex(&p::friend_id(&[0x11u8; 32]));
    let b_db = temp_db("syncb");
    {
        let db = PlayerDB::open(&b_db).unwrap();
        db.record(&remote_fc, "RemoteHunter", "10.0.0.1", p::now_unix() as i64);
    }
    let b = Server::bind(Config {
        allow: vec!["*".into()],
        player_db: b_db.clone(),
        ..base()
    }).await.unwrap();
    let a_db = temp_db("synca");
    let a = Server::bind(Config {
        peers: vec![peer_to(&b, "B")],
        player_db: a_db.clone(),
        sync_initial: Duration::from_millis(50),
        ..base()
    }).await.unwrap();

    let mut found = false;
    let deadline = tokio::time::Instant::now() + Duration::from_secs(4);
    while tokio::time::Instant::now() < deadline {
        if let Ok(db) = PlayerDB::open(&a_db) {
            if !db.search("RemoteHunter", 10).is_empty() {
                found = true;
                break;
            }
        }
        tokio::time::sleep(Duration::from_millis(50)).await;
    }
    assert!(found, "A never pulled B's player observations");
    let _ = (&a, &b);
    remove_db(&a_db);
    remove_db(&b_db);
}

#[tokio::test]
async fn ban_proposal_needs_a_second_signed_vote() {
    let cheater_fc = hex(&p::friend_id(&[0x77u8; 32]));
    let b_db = temp_db("voteb");
    {
        let db = PlayerDB::open(&b_db).unwrap();
        db.record(&cheater_fc, "Cheater", "10.0.0.2", p::now_unix() as i64);
    }
    let b = Server::bind(Config {
        allow: vec!["*".into()],
        player_db: b_db.clone(),
        sync_initial: Duration::from_secs(3600),
        ..base()
    }).await.unwrap();
    let a_db = temp_db("votea");
    let a = Server::bind(Config {
        allow: vec!["*".into()],
        peers: vec![peer_to(&b, "B")],
        player_db: a_db.clone(),
        sync_initial: Duration::from_secs(3600),
        ..base()
    }).await.unwrap();
    b.add_peer(peer_to(&a, "A")).await;

    a.create_proposal(&cheater_fc, "cheat", "evidence").await.unwrap();
    // A's proposal (and its own vote) reaches B asynchronously; B can vote once it has them.
    let deadline = tokio::time::Instant::now() + Duration::from_secs(4);
    let mut voted = false;
    let mut last = String::new();
    while tokio::time::Instant::now() < deadline {
        match b.add_vote(&cheater_fc, true).await {
            Ok(_) => {
                voted = true;
                break;
            }
            Err(e) => last = e,
        }
        tokio::time::sleep(Duration::from_millis(50)).await;
    }
    assert!(voted, "B never accepted its vote on A's proposal: {last}");
    let mut banned = false;
    let deadline = tokio::time::Instant::now() + Duration::from_secs(4);
    while tokio::time::Instant::now() < deadline {
        if a.is_friend_banned(&cheater_fc) && b.is_friend_banned(&cheater_fc) {
            banned = true;
            break;
        }
        tokio::time::sleep(Duration::from_millis(50)).await;
    }
    assert!(banned, "the two signed approvals did not activate the ban on both nodes");
    let _ = (&a, &b);
    remove_db(&a_db);
    remove_db(&b_db);
}
