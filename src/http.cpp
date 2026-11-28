#include "orbit/http.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
namespace orbit {
namespace {
std::wstring widen(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),nullptr,0);if(n<=0)return {};std::wstring o(static_cast<std::size_t>(n),L'\0');MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),o.data(),n);return o;}
}
std::string httpRequest(const std::string& url,const std::string& method,const std::string& body,std::string& error){
 URL_COMPONENTS p{};p.dwStructSize=sizeof(p);p.dwSchemeLength=DWORD(-1);p.dwHostNameLength=DWORD(-1);p.dwUrlPathLength=DWORD(-1);p.dwExtraInfoLength=DWORD(-1);auto u=widen(url);
 if(u.empty()||!WinHttpCrackUrl(u.c_str(),static_cast<DWORD>(u.size()),0,&p)){error="invalid URL";return {};}
 if(p.nScheme!=INTERNET_SCHEME_HTTP){error="only localhost HTTP endpoints are supported";return {};}
 std::wstring host(p.lpszHostName,p.dwHostNameLength);if(host!=L"localhost"&&host!=L"127.0.0.1"&&host!=L"::1"){error="network access is restricted to localhost";return {};}
 std::wstring path(p.lpszUrlPath,p.dwUrlPathLength);if(p.dwExtraInfoLength)path.append(p.lpszExtraInfo,p.dwExtraInfoLength);
 HINTERNET session=WinHttpOpen(L"ORBIT-LANG/0.7.14",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);if(!session){error="WinHTTP session could not be opened";return {};}
 WinHttpSetTimeouts(session,3000,3000,5000,60000);HINTERNET connection=WinHttpConnect(session,host.c_str(),p.nPort,0);if(!connection){WinHttpCloseHandle(session);error="cannot connect to localhost service";return {};}
 auto m=widen(method);HINTERNET request=WinHttpOpenRequest(connection,m.c_str(),path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0);if(!request){WinHttpCloseHandle(connection);WinHttpCloseHandle(session);error="cannot create HTTP request";return {};}
 const wchar_t* headers=L"Content-Type: application/json; charset=utf-8\r\nAccept: application/json\r\n";BOOL sent=WinHttpSendRequest(request,headers,DWORD(-1),body.empty()?WINHTTP_NO_REQUEST_DATA:(LPVOID)body.data(),static_cast<DWORD>(body.size()),static_cast<DWORD>(body.size()),0);
 if(!sent||!WinHttpReceiveResponse(request,nullptr))error="HTTP request failed; check that the localhost service is running";
 std::string response;if(error.empty()){DWORD available=0;do{available=0;if(!WinHttpQueryDataAvailable(request,&available)||!available)break;std::string chunk(available,'\0');DWORD read=0;if(!WinHttpReadData(request,chunk.data(),available,&read))break;chunk.resize(read);response+=chunk;if(response.size()>8u*1024u*1024u){error="HTTP response exceeds 8 MiB limit";response.clear();break;}}while(available>0);}
 WinHttpCloseHandle(request);WinHttpCloseHandle(connection);WinHttpCloseHandle(session);return response;
}
}
#else
namespace orbit { std::string httpRequest(const std::string&,const std::string&,const std::string&,std::string& error){error="HTTP transport is available only in Windows builds";return {};} }
#endif
