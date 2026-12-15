    tap(510,2130,25520);
    tap(182,515,25560);
    assert(ui.app==WIFI);
    char rows[]="bssid / frequency / signal level / flags / ssid\n"
        "b1\t2462\t-47\t[WPA2-PSK-CCMP][ESS]\tNorth Star\n"
        "b2\t2412\t-60\t[ESS]\tNorth Star\n"
        "b3\t2412\t-79\t[ESS]\tGuest\n"
        "b4\t2412\t-79\t[ESS]\t\n"
        "b5\t2412\t-79\t[ESS]\tbad\\x01\n"
        "b6\t2412\t-999\t[ESS]\tbad\n"
        "broken\n";
    assert(networks(rows,wifi.list)==2);
    assert(!strcmp(wifi.list[0].name,"North Star") && wifi.list[0].dbm==-47);
    assert(wifi.list[0].personal && !wifi.list[1].personal);
    wifi.count=7;
    wifi.ready=wifi.verified=true;
    wifi.status="Nearby networks";
    for (int i=2;i<wifi.count;i++) wifi.list[i]=(struct network){"Test network",-57-i*5,false};
    snapshot(25600,save);
#ifdef ORIOLE_JOIN
    tap(180,802,25610);
    assert(join.phase==BROWSE);
    tap(180,630,25615);
    assert(join.phase==EDIT && join.selected==0);
    tap(360,1620,25616);
    tap(82,1150,25617);
    tap(82,1150,25618);
    assert(!strcmp(join.password,"Qq") && !join.shift);
    tap(100,1620,25619);
    tap(82,1010,25620);
    assert(!strcmp(join.password,"Qq!"));
    tap(930,1630,25621);
    tap(800,1860,25622);
    assert(join.phase==EDIT && !strcmp(join.password,"Qq"));
    snapshot(25623,save);
    tap(180,1860,25624);
    assert(join.phase==BROWSE && !join.password[0] && !join.symbols);
    tap(180,640,25625);
    for (int k=0;k<70;k++) tap(82,1150,25626);
    assert(strlen(join.password)==63);
    tap(520,2125,25627);
    assert(ui.app==HOME && join.phase==BROWSE && !join.password[0]);
    tap(182,515,25628);

    struct sockaddr_in ip={0},mask={0},gw={0};
    assert(ipv4("192.0.2.12",&ip) && ipv4("255.255.255.0",&mask));
    assert(ipv4("192.0.2.1 192.0.2.2",&gw) && valid_lease(ip,mask,gw));
    assert(!ipv4("192.0.2.1/24",&gw) && !ipv4(NULL,&gw));
    assert(ipv4("198.51.100.1",&gw) && !valid_lease(ip,mask,gw));
    assert(ipv4("192.0.2.1",&gw) && ipv4("255.0.255.0",&mask) && !valid_lease(ip,mask,gw));
    const char *state="bssid=test\nssid=North Star\nid=0\npairwise_cipher=CCMP\n"
                      "key_mgmt=WPA2-PSK\nwpa_state=COMPLETED\n";
    assert(authenticated(state,"North Star") && !authenticated(state,"North"));
    assert(!authenticated("wpa_state=COMPLETED\n","North Star"));
#ifdef ORIOLE_REMOTE
    assert(local_peer(0xc0a80102,0xc0a80105,0xffffff00));
    assert(!local_peer(0xc0a80102,0xc0a80205,0xffffff00));
    assert(!local_peer(0xc0a80102,0xc0a801ff,0xffffff00));
    assert(!local_peer(0xc0000202,0xc0000205,0xffffff00));
    assert(!local_peer(0xc0a80102,0xc0a80102,0xffffff00));
    assert(!start_ssh() && remote.listener<0);
    assert(!strcmp(internet_result(0,"StoreDir: /nix/store\nPriority: 40\n"),"DNS and HTTPS verified"));
    assert(!strcmp(internet_result(0,"<html>"),"Unexpected response"));
    assert(!strcmp(internet_result(6,""),"DNS failed"));
    assert(!strcmp(internet_result(60,""),"Check clock or certificates"));
    fprintf(stderr,"Network policy, HTTPS response and SSH disabled at startup passed\n");
#endif
    int pair[2];
    assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,pair));
    wifi.fd=pair[0];
    const char *expected[]={"ADD_NETWORK","SET_NETWORK 0 ssid 4e6f7274682053746172",
        "SET_NETWORK 0 proto RSN","SET_NETWORK 0 key_mgmt WPA-PSK",
        "SET_NETWORK 0 pairwise CCMP","SET_NETWORK 0 psk \"demo-test\""};
    for (int i=0;i<6;i++) assert(send(pair[1],i?"OK\n":"0\n",i?3:2,0)==(i?3:2));
    strcpy(join.password,"demo-test");
    assert(configure_network("North Star") && !join.password[0]);
    for (int i=0;i<6;i++) {
        char got[100]={0};
        assert(recv(pair[1],got,sizeof(got),0)==(int)strlen(expected[i]));
        assert(!strcmp(got,expected[i]));
    }
    close(pair[0]);
    close(pair[1]);
    wifi.fd=-1;
    fprintf(stderr,"Password input, clearing, WPA2 control messages and DHCP validation passed\n");
#endif
    tap(720,1870,25640);
    assert(wifi.page==6);
    snapshot(25680,false);
    tap(720,1870,25720);
    assert(!wifi.page);
    tap(510,2130,25760);
    assert(ui.app==HOME);
    fprintf(stderr,"Wireless discovery parsing, pagination and navigation passed\n");

    struct country uk={"GB",0,"GB"};
    assert(firmware_gb(&uk));
    uk.revision=-1;
    assert(!firmware_gb(&uk));
    assert(!firmware_gb(&(struct country){"US",0,"GB"}));
    assert(!firmware_gb(&(struct country){"GB",0,"US"}));
    assert(!firmware_gb(&(struct country){"GBX",0,"GB"}));

    struct radio_region radio={.iface=17};
    struct nl_msg *reply=nlmsg_alloc();
    assert(reply && genlmsg_put(reply,0,0,27,0,0,NL80211_CMD_NEW_INTERFACE,0));
    assert(!nla_put_u32(reply,NL80211_ATTR_IFINDEX,17));
    assert(!nla_put_u32(reply,NL80211_ATTR_WIPHY,2));
    region_reply(reply,&radio);
    assert(radio.identified && radio.phy==2 && !radio.gb);
    nlmsg_free(reply);
    struct nl_msg *vendor=nlmsg_alloc();
    assert(vendor && genlmsg_put(vendor,0,0,27,0,0,NL80211_CMD_VENDOR,0));
    assert(region_attrs(vendor,NL80211_CMD_VENDOR,&radio));
    struct nlattr *attrs[NL80211_ATTR_MAX+1];
    assert(!genlmsg_parse(nlmsg_hdr(vendor),0,attrs,NL80211_ATTR_MAX,NULL));
    assert(nla_get_u32(attrs[NL80211_ATTR_IFINDEX])==17);
    assert(nla_get_u32(attrs[NL80211_ATTR_VENDOR_ID])==0x1a11);
    assert(nla_get_u32(attrs[NL80211_ATTR_VENDOR_SUBCMD])==0x100e);
    struct nlattr *nested=attrs[NL80211_ATTR_VENDOR_DATA];
    assert(nested && nla_is_nested(nested));
    struct nlattr *cc=nla_find(nla_data(nested),nla_len(nested),5);
    assert(cc && nla_len(cc)==3 && !memcmp(nla_data(cc),"GB",3));
    nlmsg_free(vendor);

    const char *countries[]={"GB","GB","US","00","GBX","GB"};
    for (int i=0;i<6;i++) {
        reply=nlmsg_alloc();
        assert(reply && genlmsg_put(reply,0,0,27,0,0,NL80211_CMD_GET_REG,0));
        if (i) assert(!nla_put_u32(reply,NL80211_ATTR_WIPHY,i==1?9:2));
        assert(!nla_put_string(reply,NL80211_ATTR_REG_ALPHA2,countries[i]));
        region_reply(reply,&radio);
        assert(radio.gb==(i==5));
        nlmsg_free(reply);
    }

    // No confirmed interface. Neither an automatic scan nor a rescan
    // may send anything to the simulated wpa_supplicant socket.
    int fds[2];
    assert(!socketpair(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK,0,fds));
    wifi.fd=fds[0];
    wifi.verified=false;
    for (int i=0;i<4;i++) assert(!request_scan());
    assert(!wifi.scanned && !wifi.verified && wifi.next==INT64_MAX);
    wifi.verified=true;
    wifi_tap((struct contact){160,1860,true});
    assert(!wifi.verified && !wifi.count);
    char packet[64];
    assert(recv(fds[1],packet,sizeof(packet),0)<0 && errno==EAGAIN);
    close(fds[0]);
    close(fds[1]);
    fprintf(stderr,"GB request, firmware and wiphy readbacks and scan blocking passed\n");
