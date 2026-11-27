#ifndef AGENT_HTTP_CLIENT_H
#define AGENT_HTTP_CLIENT_H

#include "agent/vc6_compat.h"
#include <string>
#include <vector>
#include <map>

namespace agent {

struct ParsedUrl {
    bool isHttps;
    std::string host;
    int port;
    std::string path; /* Starts with '/' */

    ParsedUrl() : isHttps(false), port(80), path("/") {}
};

bool ParseUrl(const std::string& url, ParsedUrl& outUrl, std::string* outErr = NULL);

class IHttpStreamSink {
public:
    virtual ~IHttpStreamSink() {}
    virtual bool OnStatusAndHeaders(int statusCode, const std::map<std::string, std::string>& headers) {
        (void)statusCode;
        (void)headers;
        return true;
    }
    /* Return false to abort transfer early */
    virtual bool OnBodyChunk(const char* data, size_t len) = 0;
};

struct HttpRequestOptions {
    std::string method;                     /* "GET" | "POST" */
    std::string url;
    std::vector<std::pair<std::string, std::string> > headers;
    std::string body;
    std::string httpProxy;                  /* Optional http://host:port */
    bool tlsVerifyPeer;
    std::string caBundlePath;
    int connectTimeoutMs;
    int readTimeoutMs;
    AgCancelToken* cancelToken;

    HttpRequestOptions()
        : method("POST"),
          tlsVerifyPeer(true),
          connectTimeoutMs(15000),
          readTimeoutMs(120000),
          cancelToken(NULL) {}
};

struct HttpResponseSummary {
    int statusCode;
    std::map<std::string, std::string> headers; /* lower-case keys */
    std::string body;                           /* Populated if no sink or on HTTP error */
    std::string errorMessage;
    bool cancelled;

    HttpResponseSummary() : statusCode(0), cancelled(false) {}
};

class HttpClient {
public:
    static bool Execute(
        const HttpRequestOptions& req,
        HttpResponseSummary& outResp,
        IHttpStreamSink* streamSink = NULL
    );

    /* Preload CA bundle once for TLS verification; returns number of loaded trust anchors */
    static size_t LoadCaBundle(const std::string& pemPath, std::string* outErr = NULL);
};

} /* namespace agent */

#endif /* AGENT_HTTP_CLIENT_H */
