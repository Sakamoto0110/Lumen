"""Alternate silhouettes for the comparison plates. Executed in study.py's scene."""
def foundry():
    # Long instrument cabinet with porcelain meter faces and a freestanding desk.
    spine=pose(0,.027,1.171)
    box(spine,0,.218,.004,2.568,.382,1.154,body,.077)
    back(spine,2.545,1.107,.43)
    for side in (-1,1):
        box(spine,side*1.241,-.037,0,.072,.135,1.081,oxide,.024)
        for i in range(6):
            cyl(spine,side*1.241,-.108,.445-i*.178,.016,.01,silver,6)
        support(side*.965,.108,.747)
        support(side*.702,-.475,.748)
        brace(I,side*.713,-.427,.584,side*.92,.136,.584)
    box(spine,0,-.015,.559,2.506,.174,.078,cover,.026)
    box(spine,0,-.078,.551,2.399,.068,.043,iron,.009)
    for j in (-1,0,1):
        box(spine,.77*j,-.113,.548,.696,.01,.017,mat('FFDB92',0,.3,2),.003)
    primary=panel(pose(-.257,0,1.384),1.004,.607,.27,cover,.042)
    screen(primary,'camera_main',0,.029,.917,.47)
    screen(primary,'limit_line',0,-.241,.685,.044)
    for s in [-1,1]:
        vents(primary,s*.418,-.002,-.241,.09,.061)
    powerbay=panel(pose(-.987,-.016,1.312),.437,.743,.213)
    power(powerbay,True)
    radar=panel(pose(.735,0,1.306),.956,.762,.242,mat('685F50',.58))
    scope(radar,-.018,0,.334)
    for a in [-1,1]:
        for b in [-1,1]:
            cyl(radar,a*.382,-.01,b*.278,.048,.024,ink,24)
            cyl(radar,a*.382,-.025,b*.278,.033,.021,button,12)
            box(radar,a*.382,-.038,b*.278,.046,.007,.006,white,0,roll=45*a)
        box(radar,a*.417,-.043,0,.025,.089,.398,iron,.01)
        box(radar,a*.417,-.091,0,.033,.032,.303,button,.012)
    status=panel(pose(-.261,-.055,.979,13),1.00,.193,.114)
    flags(status@pose(0,0,.036))
    for s in [-1,1]:
        for i in range(3):
            box(status,s*(.398+.031*i),-.002,.032,.013,.007,.058,trim,0,roll=23)
    idplate(status,0,-.032,'LUMEN     /     CDC      03',.47)
    thermal=panel(pose(-.982,-.125,.812,36),.433,.342,.123)
    screen(thermal,'thermal',0,0,.34,.264)
    comm=panel(pose(.731,-.089,.785,22),.958,.31,.126)
    screen(comm,'contact',-.173,0,.513,.207)
    keys(comm@pose(.265,0,.06))
    for i,s in enumerate(['QUERY','TRACK','STARE']):
        if i==0:keycap(comm,.142,-.063,s,.113)
        else:toggle(comm,.167+i*.092,-.057,s,i==1)
    # Stair-step band directly below the main monitor.
    shelf=panel(pose(-.258,-.245,.81,59),1.013,.318,.099)
    mini=shelf@pose(-.305,0,.008)
    for i,s in enumerate(['TRAVERSE','ELEV','SPEED']):
        meter(mini,(i-1)*.117,0,.057,s,(38,8,-26)[i])
    text(mini,0,-.002,.10,'AZ     /     EL     /     RPM',.015,maxw=.32)
    barrels(shelf@pose(.182,0,.001))
    # Ribbed desk with an inset cream switch rail and leather arm rest.
    desk=panel(pose(0,-.552,.706,74),1.781,.395,.149,cover)
    box(desk,0,.036,-.214,1.857,.133,.078,button,.029)
    for a in (-1,1):
        box(desk,.901*a,.008,-.012,.062,.159,.496,body,.021)
        box(desk,.901*a,-.072,-.017,.035,.029,.401,oxide,.012)
    station(desk@pose(-.523,0,.071))
    breakers(desk@pose(-.466,0,-.062))
    action(desk@pose(-.124,0,.071))
    cameras(desk@pose(.063,0,-.065))
    stick(desk@Matrix.Diagonal((1,.767,1,1)),.727,-.06)
    meter(desk,.232,.079,.062,'RATE',24)
    for i,label in enumerate(['POWER','ARC','SWEEP','SCALE']):
        x=.356+.121*(i%2)
        z=.091-.139*(i//2)
        if i<2:toggle(desk,x,z,label)
        else:dial(desk,x,z,label)
    vents(desk,-.76,-.003,.086,.149,.061,9)
    for s in (-1,1):
        p=pose(s*1.605,-.147,1.303,0,-s*24)
        logs(p,*(['weapons','cooling'] if s==-1 else ['power','hull']))
        accessory(p@pose(0,-.073,-.67,20),'gear_setup' if s==-1 else 'camera_aux')
        support(s*1.646,-.019,1.319,-s*24)
        side=pose(s*1.243,-.914,.763,50,-s*68)
        if s==-1:drive(side)
        else:
            cooling(side)
            f=panel(side@pose(0,0,-.307),.68,.203,.126)
            hail(f@pose(-.028,0,.008))
        support(s*1.285,-.797,.711,-s*68)
        box(p,0,.042,.45,.67,.121,.041,oxide)
        box(p,s*.352,.046,-.152,.044,.165,1.198,oxide,.018)
    return pose(-.091,-.556,.705,74)


def arc_rail(radius,z,half,sides,thick,finish):
    pts=[(radius*sin(radians(i*half/sides)),radius*cos(radians(i*half/sides))-1.45,z) for i in range(-sides,sides+1)]
    for p,q in zip(pts,pts[1:]):
        line(I,p,q,thick,finish,20)
    for x,y,h in pts[::2]:
        cyl(pose(x,y,z,90),0,0,0,thick*1.27,thick*2.5,iron,12)
def meridian():
    # Segmented pressure hoop. The centre instrument is a canted radar drum.
    for z in (.543,.673,1.094,1.484):
        arc_rail(1.842,z,78,12,.034 if z<1 else .022,bronze)
    arc_rail(1.516,.595,73,12,.024,metal_trim)
    for angle in [-66,-34,0,34,66]:
        a=radians(angle)
        support(1.859*sin(a),1.859*cos(a)-1.45,1.454,-angle)
    camera=pose(0,0,1.404,-2)
    box(camera,0,.153,0,1.07,.315,.589,iron,.095)
    box(camera,0,.065,0,1.035,.182,.551,bronze,.072)
    box(camera,0,.001,0,1.011,.126,.525,seal,.051)
    screen(camera@pose(0,-.06,0),'camera_main',0,0,.914,.452)
    for s in [-1,1]:
        box(camera,0,.042,.307*s,.748,.18,.033,bronze,.014)
        for b in [-1,1]:
            box(camera,b*.395,-.008,.289*s,.207,.181,.059,iron,.018,roll=20*s*b)
            line(camera,(b*.35,-.078,.305*s),(b*.493,-.078,.247*s),.015,bronze,16)
            cyl(camera,.47*b,-.091,.246*s,.022,.024,bronze,8)
            cyl(camera,.47*b,-.106,.246*s,.011,.009,seal,6)
        line(camera,(.547*s,.082,-.315),(.547*s,.082,.29),.039,bronze)
        line(camera,(.551*s,.082,.29),(.374*s,.082,.387),.039,bronze)
        line(camera,(.377*s,.082,.387),(0,.082,.387),.039,bronze)
        for j in range(3):
            cyl(camera,.51*s,-.017,.125*(j-1),.039,.103,iron,12)
            cyl(camera,.51*s,-.076,.125*(j-1),.022,.018,metal_trim,8)
    panel(pose(0,-.051,1.014,11),.882,.162,.122)
    screen(pose(0,-.051,1.014,11),'limit_line',0,.029,.687,.039)
    flags(pose(0,-.07,.975,11)@Matrix.Diagonal((.856,1,1,1)))
    # Radar with radial index markers and a knurled brass outer lip.
    hub=pose(0,-.298,.753,62)@Matrix.Diagonal((.796,.796,.796,1))
    cyl(hub,0,.114,0,.346,.287,body,40)
    cyl(hub,0,-.024,0,.343,.056,bronze,64)
    cyl(hub,0,-.05,0,.327,.048,seal,64)
    scope(hub@pose(0,-.065,0),0,0,.261)
    for i in range(24):
        seg=hub@pose(roll=i*15)
        if i%3==0:
            cyl(seg,0,-.087,.301,.014,.027,bronze,8)
            cyl(seg,0,-.105,.301,.007,.013,ink,6)
        else:
            box(seg,0,-.076,.305,.008,.009,.024,lime if i%2==0 else bronze,.003)
    for s in [-1,1]:
        # Separate left and right plinths, with floating cassettes above.
        upper=pose(.876*s,-.069,1.364,0,-s*23)
        panel(upper,.679,.562,.217,plate,.045)
        back(upper,.677,.54,.257)
        for i in [-1,1]:
            box(upper,0,-.014,i*.273,.612,.036,.028,bronze,.008)
        if s==-1:
            power(upper@pose(0,0,.022))
            idplate(upper,0,-.225,'DISTRIBUTION',.32)
        else:
            screen(upper,'thermal',-.153,.041,.269,.356)
            screen(upper,'camera_aux',.155,.078,.236,.236)
            idplate(upper,.155,-.101,'OPTICS',.203)
            cameras(upper@pose(.044,0,-.201))
        middle=panel(pose(.777*s,-.154,.927,24,-s*26),.687,.267,.125)
        if s==-1:
            screen(middle,'contact',-.019,0,.523,.186)
        else:barrels(middle)
        chord=panel(pose(.552*s,-.513,.754,54,-s*26),.571,.331,.168)
        if s==-1:
            keys(chord@pose(-.04,0,.091))
            keycap(chord,.204,.087,'QUERY',.096)
            station(chord@pose(.121,0,-.048))
            for j in range(3):
                toggle(chord,-.212+j*.086,-.044,('TRACK','STARE','KEEP')[j])
        else:
            stick(chord@Matrix.Diagonal((1,.71,1,1)),-.128,-.066)
            meter(chord,.04,.074,.065,'RATE',24)
            keycap(chord,.185,.081,'ACK',.104,fill=ochre)
            toggle(chord,.044,-.057,'ARM',True,True)
            toggle(chord,.149,-.05,'SALVO',False)
            toggle(chord,.226,-.057,'THERM',True,True,.068)
        wing=pose(s*1.463,-.735,1.272,2,-s*62)
        logs(wing,*(['power','hull'] if s==-1 else ['weapons','cooling']))
        # Horizontal service cassettes behind the rim.
        if s==-1:
            cool=pose(-1.263,-.94,.758,52,63)
            cooling(cool)
            accessory(pose(-1.527,-1.398,1.431,0,83),'gear_setup')
            panel(pose(-1.527,-1.398,1.084,0,83),.693,.217)
            hail(pose(-1.527,-1.398,1.084,0,83))
        else:
            drive(pose(1.485,-1.383,1.175,4,-82))
        brace(I,1.375*s,-.8,.651,1.605*s,-1.472,1.236)
    # Two mechanical angle clocks sit in their own bezels in front of the hanging panel.
    for i,s in enumerate([-1,1]):
        p=pose(.336*s,-.203,.858,21,-s*14)
        cyl(p,0,.072,0,.098,.179,iron,12)
        cyl(p,0,-.024,0,.096,.031,bronze,64)
        meter(p@pose(0,-.039,0),0,0,.091,['TRAVERSE','ELEV'][i],[38,8][i])
    pad=panel(pose(0,-.665,.729,62),.72,.195,.096,body)
    for i,s in enumerate(['POWER','SCALE','ARC','SWEEP','CADENCE','AUTO']):
        x=(i-2.5)*.11
        if i in [0,2]:toggle(pad,x,.014,s)
        elif i==5:
            box(pad,x,-.007,.002,.094,.015,.139,cover)
            toggle(pad@pose(0,-.017,0),x,.013,s,False)
        else:dial(pad,x,.011,s,.034,38-i*25)
    wing=panel(pose(.999,-.944,.766,46,-63),.686,.39,.142)
    breakers(wing@pose(0,-.008,.072))
    meter(wing,0,-.086,.074,'SPEED',-26)
    for x in [-.208,.208]:grip(wing,x,-.084,.173)
    return pose(-.114,-.472,.838,52)

