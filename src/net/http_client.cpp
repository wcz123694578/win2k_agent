#include "net/http_client.h"
#include "base/fs_utils.h"
#include "base/str_utils.h"

extern "C" {
#include "bearssl.h"
}

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "advapi32.lib")

namespace agent {

/* ---------------- WinSock 2.2 Global Initializer ---------------- */

class WinSockGuard {
public:
    WinSockGuard() : ok_(false) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) {
            ok_ = true;
        }
    }
    ~WinSockGuard() {
        if (ok_) WSACleanup();
    }
    bool IsOk() const { return ok_; }
private:
    bool ok_;
};

static bool EnsureWinSock() {
    static WinSockGuard g_wsa;
    return g_wsa.IsOk();
}

/* ---------------- URL Parser ---------------- */

bool ParseUrl(const std::string& url, ParsedUrl& outUrl, std::string* outErr) {
    std::string u = StrTrim(url);
    size_t schemeEnd;
    if (StrStartsWithIgnoreCase(u, "https://")) {
        outUrl.isHttps = true;
        outUrl.port = 443;
        schemeEnd = 8;
    } else if (StrStartsWithIgnoreCase(u, "http://")) {
        outUrl.isHttps = false;
        outUrl.port = 80;
        schemeEnd = 7;
    } else {
        if (outErr) *outErr = "URL must start with http:// or https:// : " + u;
        return false;
    }

    std::string rest = u.substr(schemeEnd);
    size_t slash = rest.find('/');
    std::string hostPort;
    if (slash == std::string::npos) {
        hostPort = rest;
        outUrl.path = "/";
    } else {
        hostPort = rest.substr(0, slash);
        outUrl.path = rest.substr(slash);
    }

    size_t colon = hostPort.find(':');
    if (colon != std::string::npos) {
        outUrl.host = hostPort.substr(0, colon);
        std::string portStr = hostPort.substr(colon + 1);
        int p = atoi(portStr.c_str());
        if (p <= 0 || p > 65535) {
            if (outErr) *outErr = "Invalid port in URL: " + u;
            return false;
        }
        outUrl.port = p;
    } else {
        outUrl.host = hostPort;
    }

    if (outUrl.host.empty()) {
        if (outErr) *outErr = "Empty host in URL: " + u;
        return false;
    }
    return true;
}

/* ---------------- BearSSL CA Trust Anchor Cache ---------------- */

class CaTrustStore {
public:
    CaTrustStore() {}
    ~CaTrustStore() { Clear(); }

    size_t EnsureLoaded(const std::string& pemPath, std::string* outErr) {
        AgScopedLock lock(mutex_);
        if (!anchors_.empty() && loadedPath_ == pemPath) {
            return anchors_.size();
        }
        ClearUnlocked();
        loadedPath_ = pemPath;

        std::string pemBytes;
        if (!FsReadFileBytes(pemPath, pemBytes, outErr, 8 * 1024 * 1024)) {
            return 0;
        }

        br_pem_decoder_context pc;
        br_pem_decoder_init(&pc);

        const unsigned char* buf = (const unsigned char*)pemBytes.data();
        size_t len = pemBytes.size();
        bool inCert = false;
        std::string derBuf;

        while (len > 0) {
            size_t pushed = br_pem_decoder_push(&pc, buf, len);
            buf += pushed;
            len -= pushed;

            int ev = br_pem_decoder_event(&pc);
            if (ev == BR_PEM_BEGIN_OBJ) {
                const char* name = br_pem_decoder_name(&pc);
                if (name && (strcmp(name, "CERTIFICATE") == 0 || strcmp(name, "TRUSTED CERTIFICATE") == 0)) {
                    inCert = true;
                    StrClear(derBuf);
                    br_pem_decoder_setdest(&pc, &CaTrustStore::PemAppendCallback, &derBuf);
                } else {
                    inCert = false;
                    br_pem_decoder_setdest(&pc, NULL, NULL);
                }
            } else if (ev == BR_PEM_END_OBJ) {
                if (inCert && !derBuf.empty()) {
                    AddDerCertUnlocked((const unsigned char*)derBuf.data(), derBuf.size());
                }
                inCert = false;
            } else if (ev == BR_PEM_ERROR) {
                inCert = false;
                br_pem_decoder_init(&pc);
            } else if (ev == 0 && len == 0) {
                break;
            }
        }
        return anchors_.size();
    }

    const br_x509_trust_anchor* GetAnchors(size_t& outCount) {
        AgScopedLock lock(mutex_);
        outCount = anchors_.size();
        return anchors_.empty() ? NULL : &anchors_[0];
    }

private:
    static void PemAppendCallback(void* destCtx, const void* src, size_t len) {
        std::string* s = (std::string*)destCtx;
        s->append((const char*)src, len);
    }

    static void DnAppendCallback(void* ctx, const void* buf, size_t len) {
        std::string* s = (std::string*)ctx;
        s->append((const char*)buf, len);
    }

    static unsigned char* DupBlob(const unsigned char* src, size_t len) {
        if (len == 0) return NULL;
        unsigned char* p = (unsigned char*)malloc(len);
        if (p) memcpy(p, src, len);
        return p;
    }

    void AddDerCertUnlocked(const unsigned char* der, size_t derLen) {
        br_x509_decoder_context dc;
        std::string dnBytes;
        br_x509_decoder_init(&dc, &CaTrustStore::DnAppendCallback, &dnBytes);
        br_x509_decoder_push(&dc, der, derLen);
        br_x509_pkey* pk = br_x509_decoder_get_pkey(&dc);
        if (!pk) return; /* Skip unsupported key types cleanly (e.g. Ed25519) */

        br_x509_trust_anchor ta;
        memset(&ta, 0, sizeof(ta));
        if (pk->key_type == BR_KEYTYPE_RSA) {
            ta.pkey.key_type = BR_KEYTYPE_RSA;
            ta.pkey.key.rsa.n = DupBlob(pk->key.rsa.n, pk->key.rsa.nlen);
            ta.pkey.key.rsa.nlen = pk->key.rsa.nlen;
            ta.pkey.key.rsa.e = DupBlob(pk->key.rsa.e, pk->key.rsa.elen);
            ta.pkey.key.rsa.elen = pk->key.rsa.elen;
        } else if (pk->key_type == BR_KEYTYPE_EC) {
            ta.pkey.key_type = BR_KEYTYPE_EC;
            ta.pkey.key.ec.curve = pk->key.ec.curve;
            ta.pkey.key.ec.q = DupBlob(pk->key.ec.q, pk->key.ec.qlen);
            ta.pkey.key.ec.qlen = pk->key.ec.qlen;
        } else {
            return;
        }
        ta.dn.data = DupBlob((const unsigned char*)dnBytes.data(), dnBytes.size());
        ta.dn.len = dnBytes.size();
        ta.flags = br_x509_decoder_isCA(&dc) ? BR_X509_TA_CA : 0;
        anchors_.push_back(ta);
    }

    void Clear() {
        AgScopedLock lock(mutex_);
        ClearUnlocked();
    }

    void ClearUnlocked() {
        size_t i;
        for (i = 0; i < anchors_.size(); ++i) {
            free(anchors_[i].dn.data);
            if (anchors_[i].pkey.key_type == BR_KEYTYPE_RSA) {
                free(anchors_[i].pkey.key.rsa.n);
                free(anchors_[i].pkey.key.rsa.e);
            } else if (anchors_[i].pkey.key_type == BR_KEYTYPE_EC) {
                free(anchors_[i].pkey.key.ec.q);
            }
        }
        anchors_.clear();
    }

    AgMutex mutex_;
    std::string loadedPath_;
    std::vector<br_x509_trust_anchor> anchors_;
};

static CaTrustStore& GetGlobalCaStore() {
    static CaTrustStore g_store;
    return g_store;
}

size_t HttpClient::LoadCaBundle(const std::string& pemPath, std::string* outErr) {
    return GetGlobalCaStore().EnsureLoaded(pemPath, outErr);
}

/*
 * Insecure / Skip-Verify X.509 validator for retro Windows 2000 environments
 * where system clock or custom LAN gateways may not match standard CA chains.
 * Decodes the server's leaf certificate (#0) to extract its public key for TLS ECDHE/RSA.
 */
struct InsecureX509Context {
    const br_x509_class* vtable;
    br_x509_decoder_context decoder;
    bool firstCert;
    bool gotLeafKey;
};

static void InsecStartChain(const br_x509_class** ctx, const char* serverName) {
    InsecureX509Context* ic = (InsecureX509Context*)ctx;
    (void)serverName;
    ic->firstCert = true;
    ic->gotLeafKey = false;
}

static void InsecStartCert(const br_x509_class** ctx, uint32_t length) {
    InsecureX509Context* ic = (InsecureX509Context*)ctx;
    (void)length;
    if (ic->firstCert) {
        br_x509_decoder_init(&ic->decoder, NULL, NULL);
    }
}

static void InsecAppend(const br_x509_class** ctx, const unsigned char* buf, size_t len) {
    InsecureX509Context* ic = (InsecureX509Context*)ctx;
    if (ic->firstCert) {
        br_x509_decoder_push(&ic->decoder, buf, len);
    }
}

static void InsecEndCert(const br_x509_class** ctx) {
    InsecureX509Context* ic = (InsecureX509Context*)ctx;
    if (ic->firstCert) {
        if (br_x509_decoder_get_pkey(&ic->decoder) != NULL) {
            ic->gotLeafKey = true;
        }
        ic->firstCert = false;
    }
}

static unsigned InsecEndChain(const br_x509_class** ctx) {
    InsecureX509Context* ic = (InsecureX509Context*)ctx;
    return ic->gotLeafKey ? 0 : BR_ERR_X509_EMPTY_CHAIN;
}

static const br_x509_pkey* InsecGetPkey(const br_x509_class* const* ctx, unsigned* usages) {
    const InsecureX509Context* ic = (const InsecureX509Context*)ctx;
    if (usages) *usages = BR_KEYTYPE_KEYX | BR_KEYTYPE_SIGN;
    return br_x509_decoder_get_pkey((br_x509_decoder_context*)&ic->decoder);
}

static const br_x509_class g_insecureX509Vtable = {
    sizeof(InsecureX509Context),
    InsecStartChain,
    InsecStartCert,
    InsecAppend,
    InsecEndCert,
    InsecEndChain,
    InsecGetPkey
};

/* ---------------- Cancellable WinSock TCP Stream ---------------- */

struct TcpChannel {
    SOCKET sock;
    int readTimeoutMs;
    AgCancelToken* cancelToken;
    bool timedOut;
    bool cancelled;
    int wsaError;

    TcpChannel()
        : sock(INVALID_SOCKET),
          readTimeoutMs(300000),
          cancelToken(NULL),
          timedOut(false),
          cancelled(false),
          wsaError(0) {}

    ~TcpChannel() {
        Close();
    }

    void Close() {
        if (sock != INVALID_SOCKET) {
            closesocket(sock);
            sock = INVALID_SOCKET;
        }
    }
};

/* Resolve IPv4 on stock Windows 2000 (inet_addr + gethostbyname, no XP+ getaddrinfo) */
static bool ResolveHostIpv4(const std::string& host, sockaddr_in& outAddr, std::string& outErr) {
    memset(&outAddr, 0, sizeof(outAddr));
    outAddr.sin_family = AF_INET;

    unsigned long ip = inet_addr(host.c_str());
    if (ip != INADDR_NONE) {
        outAddr.sin_addr.s_addr = ip;
        return true;
    }
    struct hostent* he = gethostbyname(host.c_str());
    if (!he || !he->h_addr_list || !he->h_addr_list[0]) {
        outErr = StrFormat("DNS resolution failed for host '%s' (WSA error %d)", host.c_str(), WSAGetLastError());
        return false;
    }
    memcpy(&outAddr.sin_addr, he->h_addr_list[0], sizeof(struct in_addr));
    return true;
}

static bool ConnectWithTimeout(TcpChannel& ch, const std::string& host, int port, int timeoutMs, std::string& outErr) {
    sockaddr_in addr;
    if (!ResolveHostIpv4(host, addr, outErr)) return false;
    addr.sin_port = htons((u_short)port);

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        outErr = StrFormat("socket() failed (WSA error %d)", WSAGetLastError());
        return false;
    }

    /* Non-blocking connect with 100ms select slices for responsive cancellation */
    u_long nonBlock = 1;
    ioctlsocket(s, FIONBIO, &nonBlock);

    int rc = connect(s, (struct sockaddr*)&addr, sizeof(addr));
    if (rc == SOCKET_ERROR) {
        int werr = WSAGetLastError();
        if (werr != WSAEWOULDBLOCK && werr != WSAEINPROGRESS) {
            closesocket(s);
            outErr = StrFormat("connect() to %s:%d failed (WSA error %d)", host.c_str(), port, werr);
            return false;
        }
        int waited = 0;
        bool connected = false;
        while (waited < timeoutMs) {
            if (ch.cancelToken && ch.cancelToken->IsCancelled()) {
                ch.cancelled = true;
                closesocket(s);
                outErr = "Cancelled during connect";
                return false;
            }
            fd_set wfds, efds;
            FD_ZERO(&wfds);
            FD_ZERO(&efds);
            FD_SET(s, &wfds);
            FD_SET(s, &efds);
            struct timeval tv;
            tv.tv_sec = 0;
            tv.tv_usec = 100 * 1000; /* 100ms */
            int sel = select(0, NULL, &wfds, &efds, &tv);
            if (sel > 0) {
                int soErr = 0;
                int optLen = sizeof(soErr);
                getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&soErr, &optLen);
                if (soErr == 0 && FD_ISSET(s, &wfds)) {
                    connected = true;
                    break;
                }
                closesocket(s);
                outErr = StrFormat("Connection refused or failed to %s:%d (WSA error %d)", host.c_str(), port, soErr);
                return false;
            }
            waited += 100;
        }
        if (!connected) {
            ch.timedOut = true;
            closesocket(s);
            outErr = StrFormat("Connection timed out after %d ms to %s:%d", timeoutMs, host.c_str(), port);
            return false;
        }
    }

    nonBlock = 0;
    ioctlsocket(s, FIONBIO, &nonBlock);
    {
        BOOL optTrue = TRUE;
        setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char*)&optTrue, sizeof(optTrue));
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&optTrue, sizeof(optTrue));
    }
    ch.sock = s;
    return true;
}

static int TcpReadSlice(void* ctx, unsigned char* buf, size_t len) {
    TcpChannel* ch = (TcpChannel*)ctx;
    int waited = 0;
    while (waited < ch->readTimeoutMs) {
        if (ch->cancelToken && ch->cancelToken->IsCancelled()) {
            ch->cancelled = true;
            return -1;
        }
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(ch->sock, &rfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 150 * 1000; /* 150ms slice */
        int sel = select(0, &rfds, NULL, NULL, &tv);
        if (sel < 0) {
            int serr = WSAGetLastError();
            if (serr == WSAEINTR) continue;
            ch->wsaError = serr;
            return -1;
        }
        if (sel == 0) {
            waited += 150;
            continue;
        }
        int r = recv(ch->sock, (char*)buf, (int)ag_min<size_t>(len, 32768), 0);
        if (r < 0) {
            int rerr = WSAGetLastError();
            if (rerr == WSAEWOULDBLOCK || rerr == WSAEINTR) {
                waited += 10;
                continue;
            }
            ch->wsaError = rerr;
            return -1;
        }
        if (r == 0) return -1;
        return r;
    }
    ch->timedOut = true;
    return -1;
}

static int TcpWriteSlice(void* ctx, const unsigned char* buf, size_t len) {
    TcpChannel* ch = (TcpChannel*)ctx;
    int waited = 0;
    while (waited < ch->readTimeoutMs) {
        if (ch->cancelToken && ch->cancelToken->IsCancelled()) {
            ch->cancelled = true;
            return -1;
        }
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(ch->sock, &wfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 150 * 1000;
        int sel = select(0, NULL, &wfds, NULL, &tv);
        if (sel < 0) {
            int serr = WSAGetLastError();
            if (serr == WSAEINTR) continue;
            ch->wsaError = serr;
            return -1;
        }
        if (sel == 0) {
            waited += 150;
            continue;
        }
        int w = send(ch->sock, (const char*)buf, (int)ag_min<size_t>(len, 32768), 0);
        if (w < 0) {
            int werr = WSAGetLastError();
            if (werr == WSAEWOULDBLOCK || werr == WSAEINTR) {
                waited += 10;
                continue;
            }
            ch->wsaError = werr;
            return -1;
        }
        if (w == 0) return -1;
        return w;
    }
    ch->timedOut = true;
    return -1;
}

static bool TcpWriteAllRaw(TcpChannel& ch, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = TcpWriteSlice(&ch, (const unsigned char*)(data + sent), len - sent);
        if (n <= 0) return false;
        sent += (size_t)n;
    }
    return true;
}

/* Abstract transport stream over plain TCP or BearSSL */
class IByteStream {
public:
    virtual ~IByteStream() {}
    virtual bool WriteAll(const char* data, size_t len) = 0;
    virtual int ReadSome(char* buf, size_t maxLen) = 0; /* >0 bytes, <=0 EOF or error */
    virtual std::string DescribeTransportError() const = 0;
};

class PlainTcpStream : public IByteStream {
public:
    explicit PlainTcpStream(TcpChannel& ch) : ch_(ch) {}
    virtual bool WriteAll(const char* data, size_t len) {
        return TcpWriteAllRaw(ch_, data, len);
    }
    virtual int ReadSome(char* buf, size_t maxLen) {
        return TcpReadSlice(&ch_, (unsigned char*)buf, maxLen);
    }
    virtual std::string DescribeTransportError() const {
        if (ch_.cancelled) return "Request cancelled";
        if (ch_.timedOut) return "Socket read timed out";
        if (ch_.wsaError != 0) return StrFormat("Socket error (WSA %d)", ch_.wsaError);
        return "";
    }
private:
    TcpChannel& ch_;
};

class BearSslStream : public IByteStream {
public:
    BearSslStream(TcpChannel& ch, const std::string& serverHost, bool verifyPeer, const std::string& caPath, std::string& outInitErr)
        : ch_(ch), valid_(false) {
        iobuf_.resize(BR_SSL_BUFSIZE_BIDI, 0);
        if (verifyPeer) {
            size_t taCount = 0;
            if (!caPath.empty()) {
                GetGlobalCaStore().EnsureLoaded(caPath, NULL);
            }
            const br_x509_trust_anchor* tas = GetGlobalCaStore().GetAnchors(taCount);
            if (taCount == 0) {
                outInitErr = "TLS peer verification enabled, but no CA certificates could be loaded from '" +
                             caPath + "'. Set tls_verify_peer = false in agent.ini or provide certs\\cacert.pem.";
                return;
            }
            br_ssl_client_init_full(&sc_, &xc_, tas, taCount);
        } else {
            /* Initialize full cipher suites with dummy minimal context, then swap in InsecureX509Context */
            br_ssl_client_init_full(&sc_, &xc_, NULL, 0);
            insec_.vtable = &g_insecureX509Vtable;
            insec_.firstCert = true;
            insec_.gotLeafKey = false;
            br_ssl_engine_set_x509(&sc_.eng, &insec_.vtable);
        }
        br_ssl_engine_set_buffer(&sc_.eng, &iobuf_[0], iobuf_.size(), 1);
        if (!br_ssl_client_reset(&sc_, serverHost.c_str(), 0)) {
            outInitErr = StrFormat("BearSSL client reset failed (error %d)", br_ssl_engine_last_error(&sc_.eng));
            return;
        }
        br_sslio_init(&ioc_, &sc_.eng, TcpReadSlice, &ch_, TcpWriteSlice, &ch_);
        valid_ = true;
    }

    bool IsValid() const { return valid_; }

    virtual bool WriteAll(const char* data, size_t len) {
        if (len > 0 && br_sslio_write_all(&ioc_, data, len) < 0) return false;
        return br_sslio_flush(&ioc_) == 0;
    }

    virtual int ReadSome(char* buf, size_t maxLen) {
        return br_sslio_read(&ioc_, buf, maxLen);
    }

    virtual std::string DescribeTransportError() const {
        if (ch_.cancelled) return "Request cancelled";
        if (ch_.timedOut) return "TLS read timed out";
        int err = br_ssl_engine_last_error(&sc_.eng);
        if (err != 0) {
            if (err == BR_ERR_X509_NOT_TRUSTED) {
                return "TLS X.509 certificate not trusted (error 62). Check certs\\cacert.pem or set tls_verify_peer=false.";
            }
            if (err == BR_ERR_X509_EXPIRED) {
                return "TLS X.509 certificate expired or system clock wrong (error 54). Check Windows 2000 date/time!";
            }
            if (ch_.wsaError != 0) {
                return StrFormat("TLS BearSSL error %d (WSA %d)", err, ch_.wsaError);
            }
            return StrFormat("TLS BearSSL error %d", err);
        }
        if (ch_.wsaError != 0) return StrFormat("Socket error (WSA %d)", ch_.wsaError);
        return "";
    }

private:
    TcpChannel& ch_;
    br_ssl_client_context sc_;
    br_x509_minimal_context xc_;
    InsecureX509Context insec_;
    std::vector<unsigned char> iobuf_;
    br_sslio_context ioc_;
    bool valid_;
};

/* ---------------- HTTP Proxy CONNECT Tunnel ---------------- */

static bool EstablishProxyTunnel(TcpChannel& ch, const std::string& targetHost, int targetPort, std::string& outErr) {
    std::string req = StrFormat(
        "CONNECT %s:%d HTTP/1.1\r\n"
        "Host: %s:%d\r\n"
        "Proxy-Connection: keep-alive\r\n\r\n",
        targetHost.c_str(), targetPort, targetHost.c_str(), targetPort
    );
    if (!TcpWriteAllRaw(ch, req.data(), req.size())) {
        outErr = "Failed sending CONNECT request to HTTP proxy";
        return false;
    }
    std::string hdr;
    char chBuf[256];
    while (hdr.find("\r\n\r\n") == std::string::npos && hdr.size() < 16384) {
        int n = TcpReadSlice(&ch, (unsigned char*)chBuf, 1);
        if (n <= 0) {
            outErr = "Proxy closed connection during CONNECT";
            return false;
        }
        StrPush(hdr, chBuf[0]);
    }
    if (!StrStartsWithIgnoreCase(hdr, "HTTP/1.1 200") && !StrStartsWithIgnoreCase(hdr, "HTTP/1.0 200")) {
        size_t eol = hdr.find("\r\n");
        outErr = "HTTP proxy CONNECT rejected: " + (eol != std::string::npos ? hdr.substr(0, eol) : hdr);
        return false;
    }
    return true;
}

/* ---------------- HTTP/1.1 Response & Chunked Decoder ---------------- */

static bool ParseHttpHeaders(
    const std::string& rawHeaderBlock,
    int& outStatusCode,
    std::map<std::string, std::string>& outHeaders,
    std::string& outErr
) {
    outHeaders.clear();
    std::vector<std::string> lines;
    StrSplitLines(rawHeaderBlock, lines);
    if (lines.empty()) {
        outErr = "Empty HTTP response header";
        return false;
    }
    /* e.g. HTTP/1.1 200 OK */
    const std::string& statusLine = lines[0];
    size_t sp1 = statusLine.find(' ');
    if (sp1 == std::string::npos) {
        outErr = "Malformed HTTP status line: " + statusLine;
        return false;
    }
    outStatusCode = atoi(StrTrim(statusLine.substr(sp1 + 1)).c_str());
    size_t i;
    for (i = 1; i < lines.size(); ++i) {
        if (lines[i].empty()) continue;
        size_t colon = lines[i].find(':');
        if (colon == std::string::npos) continue;
        std::string k = StrToLower(StrTrim(lines[i].substr(0, colon)));
        std::string v = StrTrim(lines[i].substr(colon + 1));
        outHeaders[k] = v;
    }
    return true;
}

static bool ReadExactBytes(IByteStream& stream, std::string& prefetch, size_t count, std::string& outChunk) {
    StrClear(outChunk);
    outChunk.reserve(count);
    while (outChunk.size() < count) {
        if (!prefetch.empty()) {
            size_t take = ag_min<size_t>(prefetch.size(), count - outChunk.size());
            outChunk.append(prefetch.data(), take);
            prefetch.erase(0, take);
            continue;
        }
        char buf[8192];
        size_t want = ag_min<size_t>(sizeof(buf), count - outChunk.size());
        int n = stream.ReadSome(buf, want);
        if (n <= 0) return false;
        outChunk.append(buf, (size_t)n);
    }
    return true;
}

static bool ReadLineCrlf(IByteStream& stream, std::string& prefetch, std::string& outLine) {
    StrClear(outLine);
    for (;;) {
        size_t nl = prefetch.find('\n');
        if (nl != std::string::npos) {
            outLine = prefetch.substr(0, nl);
            if (!outLine.empty() && outLine[outLine.size() - 1] == '\r') {
                outLine.erase(outLine.size() - 1);
            }
            prefetch.erase(0, nl + 1);
            return true;
        }
        if (prefetch.size() > 65536) return false;
        char buf[4096];
        int n = stream.ReadSome(buf, sizeof(buf));
        if (n <= 0) return false;
        prefetch.append(buf, (size_t)n);
    }
}

bool HttpClient::Execute(
    const HttpRequestOptions& req,
    HttpResponseSummary& outResp,
    IHttpStreamSink* streamSink
) {
    outResp = HttpResponseSummary();
    if (!EnsureWinSock()) {
        outResp.errorMessage = "WSAStartup failed";
        return false;
    }

    ParsedUrl target;
    if (!ParseUrl(req.url, target, &outResp.errorMessage)) {
        return false;
    }

    ParsedUrl proxyUrl;
    bool useProxy = false;
    if (!StrTrim(req.httpProxy).empty()) {
        if (!ParseUrl(req.httpProxy, proxyUrl, &outResp.errorMessage)) {
            return false;
        }
        useProxy = true;
    }

    TcpChannel tcp;
    tcp.readTimeoutMs = req.readTimeoutMs > 0 ? req.readTimeoutMs : 120000;
    tcp.cancelToken = req.cancelToken;

    std::string connectHost = useProxy ? proxyUrl.host : target.host;
    int connectPort = useProxy ? proxyUrl.port : target.port;
    int connTimeout = req.connectTimeoutMs > 0 ? req.connectTimeoutMs : 15000;

    if (!ConnectWithTimeout(tcp, connectHost, connectPort, connTimeout, outResp.errorMessage)) {
        outResp.cancelled = tcp.cancelled;
        return false;
    }

    if (useProxy && target.isHttps) {
        if (!EstablishProxyTunnel(tcp, target.host, target.port, outResp.errorMessage)) {
            outResp.cancelled = tcp.cancelled;
            return false;
        }
    }

    PlainTcpStream* plainPtr = NULL;
    BearSslStream* tlsPtr = NULL;
    IByteStream* stream = NULL;

    if (target.isHttps) {
        std::string tlsInitErr;
        tlsPtr = new BearSslStream(tcp, target.host, req.tlsVerifyPeer, req.caBundlePath, tlsInitErr);
        if (!tlsPtr->IsValid()) {
            delete tlsPtr;
            outResp.errorMessage = tlsInitErr;
            return false;
        }
        stream = tlsPtr;
    } else {
        plainPtr = new PlainTcpStream(tcp);
        stream = plainPtr;
    }

    /* Assemble HTTP/1.1 request */
    std::string requestPath = (useProxy && !target.isHttps) ? req.url : target.path;
    std::string hostHeader = target.host;
    if ((target.isHttps && target.port != 443) || (!target.isHttps && target.port != 80)) {
        hostHeader += ":" + IntToStr(target.port);
    }

    std::string rawReq;
    rawReq.reserve(512 + req.body.size());
    rawReq += (req.method.empty() ? "POST" : req.method) + " " + requestPath + " HTTP/1.1\r\n";
    rawReq += "Host: " + hostHeader + "\r\n";
    rawReq += "User-Agent: Win2KAgent/1.0\r\n";
    rawReq += "Connection: close\r\n";

    bool hasContentLength = false;
    size_t i;
    for (i = 0; i < req.headers.size(); ++i) {
        if (StrToLower(req.headers[i].first) == "content-length") hasContentLength = true;
        rawReq += req.headers[i].first + ": " + req.headers[i].second + "\r\n";
    }
    if (!req.body.empty() && !hasContentLength) {
        rawReq += "Content-Length: " + IntToStr((int)req.body.size()) + "\r\n";
    }
    rawReq += "\r\n";
    rawReq += req.body;

    if (!stream->WriteAll(rawReq.data(), rawReq.size())) {
        outResp.cancelled = tcp.cancelled;
        outResp.errorMessage = stream->DescribeTransportError();
        if (outResp.errorMessage.empty()) outResp.errorMessage = "Failed sending HTTP request";
        delete tlsPtr;
        delete plainPtr;
        return false;
    }

    /* Read until \r\n\r\n */
    std::string prefetch;
    size_t hdrEnd = std::string::npos;
    while (hdrEnd == std::string::npos) {
        char buf[4096];
        int n = stream->ReadSome(buf, sizeof(buf));
        if (n <= 0) {
            outResp.cancelled = tcp.cancelled;
            outResp.errorMessage = stream->DescribeTransportError();
            if (outResp.errorMessage.empty()) outResp.errorMessage = "Connection closed before HTTP response headers";
            delete tlsPtr;
            delete plainPtr;
            return false;
        }
        prefetch.append(buf, (size_t)n);
        hdrEnd = prefetch.find("\r\n\r\n");
        if (prefetch.size() > 65536 && hdrEnd == std::string::npos) {
            outResp.errorMessage = "HTTP response headers exceed 64KB";
            delete tlsPtr;
            delete plainPtr;
            return false;
        }
    }

    std::string headerBlock = prefetch.substr(0, hdrEnd);
    prefetch.erase(0, hdrEnd + 4);

    if (!ParseHttpHeaders(headerBlock, outResp.statusCode, outResp.headers, outResp.errorMessage)) {
        delete tlsPtr;
        delete plainPtr;
        return false;
    }

    bool useSink = (streamSink != NULL) && (outResp.statusCode >= 200 && outResp.statusCode < 300);
    if (streamSink) {
        if (!streamSink->OnStatusAndHeaders(outResp.statusCode, outResp.headers)) {
            delete tlsPtr;
            delete plainPtr;
            return true;
        }
    }

    /* Decode body: chunked vs Content-Length vs read-until-EOF */
    std::string te = StrToLower(outResp.headers["transfer-encoding"]);
    bool isChunked = (te.find("chunked") != std::string::npos);

    if (isChunked) {
        bool gotFinalZeroChunk = false;
        bool sinkStoppedEarly = false;
        for (;;) {
            std::string sizeLine;
            if (!ReadLineCrlf(*stream, prefetch, sizeLine)) break;
            size_t semi = sizeLine.find(';');
            if (semi != std::string::npos) sizeLine = sizeLine.substr(0, semi);
            sizeLine = StrTrim(sizeLine);
            if (sizeLine.empty()) continue;
            unsigned long chunkLen = strtoul(sizeLine.c_str(), NULL, 16);
            if (chunkLen == 0) {
                /* Final 0 chunk */
                gotFinalZeroChunk = true;
                break;
            }
            size_t remaining = (size_t)chunkLen;
            while (remaining > 0) {
                size_t step = ag_min<size_t>(remaining, 8192);
                std::string piece;
                if (!ReadExactBytes(*stream, prefetch, step, piece)) {
                    outResp.cancelled = tcp.cancelled;
                    outResp.errorMessage = stream->DescribeTransportError();
                    if (outResp.errorMessage.empty()) {
                        outResp.errorMessage = "Chunked stream truncated mid-chunk";
                    }
                    delete tlsPtr;
                    delete plainPtr;
                    return false;
                }
                remaining -= piece.size();
                if (useSink) {
                    if (!streamSink->OnBodyChunk(piece.data(), piece.size())) {
                        sinkStoppedEarly = true;
                        break;
                    }
                } else {
                    outResp.body.append(piece);
                }
            }
            if (sinkStoppedEarly) break;
            /* Consume trailing CRLF after chunk */
            std::string dummyCrlf;
            if (!ReadLineCrlf(*stream, prefetch, dummyCrlf)) break;
        }
        if (!gotFinalZeroChunk && !sinkStoppedEarly) {
            outResp.cancelled = tcp.cancelled;
            outResp.errorMessage = stream->DescribeTransportError();
            if (outResp.errorMessage.empty()) {
                outResp.errorMessage = "HTTP chunked stream closed prematurely";
            }
            delete tlsPtr;
            delete plainPtr;
            return false;
        }
    } else if (outResp.headers.find("content-length") != outResp.headers.end()) {
        ag_int64 contentLen = ag_atoi64(outResp.headers["content-length"].c_str());
        size_t remaining = contentLen > 0 ? (size_t)contentLen : 0;
        while (remaining > 0) {
            if (!prefetch.empty()) {
                size_t take = ag_min<size_t>(prefetch.size(), remaining);
                if (useSink) {
                    if (!streamSink->OnBodyChunk(prefetch.data(), take)) break;
                } else {
                    outResp.body.append(prefetch.data(), take);
                }
                prefetch.erase(0, take);
                remaining -= take;
                continue;
            }
            char buf[8192];
            size_t want = ag_min<size_t>(sizeof(buf), remaining);
            int n = stream->ReadSome(buf, want);
            if (n <= 0) break;
            remaining -= (size_t)n;
            if (useSink) {
                if (!streamSink->OnBodyChunk(buf, (size_t)n)) break;
            } else {
                outResp.body.append(buf, (size_t)n);
            }
        }
    } else {
        /* Read until connection close / EOF */
        if (!prefetch.empty()) {
            if (useSink) {
                streamSink->OnBodyChunk(prefetch.data(), prefetch.size());
            } else {
                outResp.body.append(prefetch);
            }
            StrClear(prefetch);
        }
        for (;;) {
            char buf[8192];
            int n = stream->ReadSome(buf, sizeof(buf));
            if (n <= 0) break;
            if (useSink) {
                if (!streamSink->OnBodyChunk(buf, (size_t)n)) break;
            } else {
                outResp.body.append(buf, (size_t)n);
            }
        }
    }

    outResp.cancelled = tcp.cancelled;
    std::string transErr = stream->DescribeTransportError();
    delete tlsPtr;
    delete plainPtr;

    if (outResp.cancelled) {
        outResp.errorMessage = "Cancelled";
        return false;
    }
    if (tcp.timedOut) {
        outResp.errorMessage = transErr.empty() ? "HTTP stream timed out" : transErr;
        return false;
    }
    return true;
}

} /* namespace agent */
