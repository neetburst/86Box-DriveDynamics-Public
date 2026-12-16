/* SPDX-License-Identifier: GPL-2.0-or-later */
static char prefix[64],authority[64];
static int send_all(SOCKET client,const void *data,int n){
    const char *p=data;
    while(n>0){int sent=send(client,p,n,0);if(sent<=0)return 0;p+=sent;n-=sent;}
    return 1;
}
static void reply(SOCKET client,int status,const char *type,const void *data,int len){
    char header[512];
    int n=snprintf(header,sizeof header,
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\n"
        "Connection: close\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\n"
        "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n\r\n",
        status,status==200?"OK":"Error",type,len);
    if(send_all(client,header,n)&&len)send_all(client,data,len);
}
static void asset(SOCKET client,const char *path,const char *mime){
    FILE *f=fopen(path,"rb");
    if(!f){reply(client,404,"text/plain",NULL,0);return;}
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    char *data=n>0&&n<16000000 ? malloc(n) : NULL;
    if(data && fread(data,1,n,f)==(size_t)n)reply(client,200,mime,data,n);
    else reply(client,500,"text/plain",NULL,0);
    free(data);fclose(f);
}
static int header_matches(const char *req,const char *field){
    size_t n=strlen(field);
    for(const char *p=req;(p=strstr(p,"\r\n")) && p[2]!='\r';p+=2)
        if(!_strnicmp(p,field,n))return 1;
    return 0;
}
static int serve(SOCKET client){
    DWORD timeout=3000;
    setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof timeout);
    setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof timeout);
    char req[8192]={0},method[8],url[512],host[100];int used=0;
    while(!strstr(req,"\r\n\r\n")){
        int n=recv(client,req+used,sizeof(req)-1-used,0);if(n<=0)return 0;
        used+=n;req[used]=0;
    }
    snprintf(host,sizeof host,"\r\nHost: %s\r\n",authority);
    if(sscanf(req,"%7s %511s",method,url)!=2||!header_matches(req,host)||strncmp(url,prefix,strlen(prefix))){
        reply(client,404,"text/plain",NULL,0);return 0;
    }
    char *path=url+strlen(prefix);
    if(!strcmp(method,"GET")){
        if(!*path||*path=='?')asset(client,"index.html","text/html; charset=utf-8");
        else if(!strncmp(path,"microscope.html",15))asset(client,"microscope.html","text/html; charset=utf-8");
        else if(!strcmp(path,"design.md"))asset(client,"design.md","text/plain; charset=utf-8");
        else if(!strcmp(path,"inventory"))reply(client,200,"text/plain",profiles,(int)strlen(profiles));
        else if(!strcmp(path,"ping"))reply(client,200,"text/plain",NULL,0);
        else {reply(client,404,"text/plain",NULL,0);return 0;}
        return 1;
    }
    char origin[120];
    snprintf(origin,sizeof origin,"\r\nOrigin: http://%s\r\n",authority);
    if(!strcmp(method,"POST")&&header_matches(req,origin)){
        unsigned a,k,p,q,pos,s,g,ms;
        if(sscanf(path,"scope?%u,%u,%u,%u,%u,%u,%u",&a,&k,&p,&q,&pos,&s,&g)==7 &&
           scope(a,k,p,q,pos,s,g)){
            reply(client,200,"application/octet-stream",traces,sizeof traces);return 1;
        }
        if(sscanf(path,"run?%u,%u,%u,%u,%u,%u,%u,%u",&a,&k,&p,&q,&pos,&s,&g,&ms)==8 &&
           ms<=MAX_MS&&command(a,k,p,q,pos,s,g)){
            int bytes=render(ms);
            reply(client,200,"application/octet-stream",packet,bytes);return 1;
        }
    }
    reply(client,400,"text/plain","Invalid drive request",21);return 0;
}
static int start(int console){
    if(ps_version()!=PS_ABI_VERSION)return 1;
    char dir[MAX_PATH];
    if(!GetModuleFileNameA(NULL,dir,sizeof dir)||!strrchr(dir,'\\'))return 1;
    *strrchr(dir,'\\')=0;if(!SetCurrentDirectoryA(dir))return 1;
    WSADATA w;if(WSAStartup(MAKEWORD(2,2),&w))return 1;
    SOCKET server=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    int len=sizeof addr;
    if(bind(server,(struct sockaddr*)&addr,len)||getsockname(server,(struct sockaddr*)&addr,&len)||listen(server,8))return 1;
    unsigned nonce[4];
    if(BCryptGenRandom(NULL,(PUCHAR)nonce,sizeof nonce,BCRYPT_USE_SYSTEM_PREFERRED_RNG))return 1;
    snprintf(prefix,sizeof prefix,"/%08x%08x%08x%08x/",nonce[0],nonce[1],nonce[2],nonce[3]);
    snprintf(authority,sizeof authority,"127.0.0.1:%u",ntohs(addr.sin_port));
    char url[160];snprintf(url,sizeof url,"http://%s%s",authority,prefix);
    inventory();
    if(console){puts(url);fflush(stdout);}
    else if((INT_PTR)ShellExecuteA(NULL,"open",url,NULL,NULL,SW_SHOWNORMAL)<=32)return 1;
    ULONGLONG expiry=GetTickCount64()+90000;
    while(GetTickCount64()<expiry){
        fd_set readset;FD_ZERO(&readset);FD_SET(server,&readset);
        struct timeval tv={2,0};
        if(select(0,&readset,NULL,NULL,&tv)<=0)continue;
        SOCKET client=accept(server,NULL,NULL);if(client==INVALID_SOCKET)continue;
        if(serve(client))expiry=GetTickCount64()+90000;
        closesocket(client);
    }
    closesocket(server);WSACleanup();ps_media_destroy(b.medium);if(b.d)ps_destroy(b.d);return 0;
}
int main(int argc,char **argv){
    int console=argc==2&&!strcmp(argv[1],"--test");
    int rc=start(console);
    if(rc&&!console)MessageBoxA(NULL,"Could not start the local drive viewer. Check the DLL and default browser.","Drive Atlas",MB_ICONERROR);
    return rc;
}
