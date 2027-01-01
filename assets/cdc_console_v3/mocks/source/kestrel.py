"""Kestrel second design study. This scene has no runtime bindings or game export."""

def spine(t,width,height,depth=.21):
    box(t,0,depth*.5+.013,0,width,depth,height,body,.037)
    box(t,0,.017,0,width-.03,.038,height-.027,iron,.014)
    box(t,0,.006,0,width-.054,.014,height-.038,plate,.005)
    for a in (-1,1):
        x=a*(width/2-.023)
        box(t,x,-.014,0,.026,.051,height-.082,trim,.01)
        for b in (-1,1):
            z=b*(height/2-.116)
            box(t,x,-.026,z,.038,.055,.068,iron,.006)
            bolt(t,x,z,-.057,.009)
    box(t,0,-.016,height*.5-.016,width-.054,.095,.043,cover,.01)
    box(t,0,-.057,height*.5-.026,width-.13,.012,.014,trim,.003)
    back(t,width-.017,height-.025,depth+.028)
    return t

def page(t,num,caption,z,w):
    # A rotary selector identifies the currently open page on each display.
    a=t@pose(0,-.002,z)
    x=-w/2+.051
    box(a,0,-.007,0,w,.015,.076,body,.007)
    text(a,x,-.016,0,f'{num:02}',.025,white,.055,True)
    tag(a@pose(0,-.02,0),-.006,0,'',min(.442,w-.211),mat('86CAB8',0,.3,.48),.052)
    text(a,-.006,-.036,0,caption,.023,ink,min(.403,w-.235),True)
    dt=a@pose(w/2-.055,-.01,0)
    cyl(dt,0,-.015,0,.041,.022,seal)
    for j in range(8):
        box(dt@pose(roll=45*j),0,-.03,.036,.003,.003,.009,white,.0005)
    cyl(dt,0,-.038,0,.027,.028,knob,12)
    box(dt@pose(roll=45*(num-2)),0,-.055,.013,.007,.005,.027,key)
    box(a,x+.047,-.017,0,.004,.003,.049,trim,0)

def cabinet(t,a):
    spine(t,.613,1.099)
    if a<0:
        scope(t,0,.251,.224)
        screen(t,'contact',-.027,-.206,.432,.246)
        page(t@pose(-.017,0,0),1,'CONTACT',-.424,.454)
    else:
        screen(t,'thermal',.023,.307,.416,.322)
        page(t@pose(.026,0,0),2,'THERMAL',.045,.443)
        for i,bus in enumerate('AB'):
            x=-.128+i*.256
            sub=t@pose(x,-.004,-.236)
            box(sub,0,-.008,0,.24,.021,.442,body,.009)
            text(sub,-.057,-.023,.185,bus,.027,white,.053,True)
            tag(sub@pose(0,-.021,0),.035,.185,'TRIP',.106,None,.032)
            for j,k in enumerate(('LOAD','BUS °C')):
                meter(sub@pose(0,-.02,0),0,.061-.183*j,.088,k,((35,-47),(7,-29))[i][j])
    return t

def stick_pair():
    for s in (-1,1):
        # The stock cushion ends at Y -1.177. Its steel support extends to the gimbal base.
        x=.351*s
        line(I,(s*.288,-1.217,.633),(x,-1.086,.633),.029,iron,10)
        box(I,x,-1.076,.629,.109,.405,.053,iron,.017)
        box(I,x,-.971,.657,.144,.194,.069,body,.018)
        box(I,x,-.971,.687,.137,.182,.021,seal,.008)
        box(I,x,-.977,.66,.149,.138,.012,trim,.004)
        plate_base=pose(x,-.977,.696,90)
        for i in range(5):
            cyl(plate_base,0,-.007-i*.007,.008,.05-.005*i,.012,wire if i%2 else ink,24)
        line(I,(x,-.967,.723),(x,-.94,.817),.016,metal_trim,20)
        h=pose(x,-.942,.817,9,-s*16)
        box(h,0,0,-.006,.05,.055,.128,seal,.018)
        for i in range(5):
            box(h,0,-.003,-.057+.018*i,.052,.057,.01,iron,.005)
        if s==1:
            box(h,0,-.005,.065,.08,.07,.079,body,.017)
            cyl(h,0,-.044,.071,.026,.019,ink)
            cyl(h,0,-.056,.071,.021,.013,red)
            text(h,0,-.064,.071,'FIRE',.01,white,.035,True)
        else:
            box(h,0,-.003,.056,.096,.055,.058,knob,.015)
            box(h,0,-.029,.056,.083,.007,.036,ink,.003)
            text(h,0,-.034,.056,'BRAKE',.014,white,.072,True)
            line(h,(-.043,-.002,.085),(.043,-.002,.085),.009,trim)
        text(plate_base,0,-.004,-.064,'TRIM' if s<0 else 'AIM',.015,white,.091,True)

def protected(t,x,label,index,on,off):
    # Physical surrounds, embossed legends and the lever position distinguish each family.
    p=t@pose(x,-.004,0)
    box(p,0,0,0,.157,.014,.241,cover,.005)
    box(p,0,-.009,0,.147,.009,.229,plate,.004)
    box(p,0,-.016,-.09,.138,.007,.035,seal,.003)
    text(p,0,-.021,-.089,label,.017,white,.13,True)
    for a in (-1,1):
        for b in (-1,1):bolt(p,.068*a,.105*b,-.015,.004)
    q=p@pose(-.022,-.018,.012)
    g=red if index in (0,1) else (ochre if index in (2,3) else knob)
    box(q,0,-.003,0,.086,.012,.131,ink,.005)
    cyl(q,0,-.018,0,.026,.026,metal_trim,6)
    cyl(q,0,-.029,0,.017,.01,seal)
    for side in [-1,1]:
        box(q,side*.039,-.029,0,.008,.061,.125,g,.004)
        box(q,side*.039,-.059,.024,.009,.012,.077,g,.004)
    line(q,(-.046,-.042,.061),(.046,-.042,.061),.009,iron)
    for j in range(4):
        line(q,(-.034+j*.021,-.042,.061),(-.024+j*.021,-.042,.061),.0092,g)
    # Lifted covers have a hinge pin and the same knurled catch as closed covers.
    cover_angle=109 if index in (0,4) else 0
    lid=q@pose(0,-.042,.061,-cover_angle)
    for s in (-1,1):
        box(lid,s*.032,0,-.059,.008,.014,.116,g,.003)
    box(lid,0,0,-.113,.071,.017,.016,g,.003)
    for j in range(3):
        box(lid,(j-1)*.019,-.009,-.113,.006,.005,.016,iron,.001)
    offset=-.022 if index in (1,2) else .022
    line(q,(0,-.028,0),(0,-.067,offset),.008,silver)
    if index<2:box(q,0,-.068,offset,.034,.022,.017,key,.005)
    elif index<4:cyl(q,0,-.066,offset,.015,.023,key,12)
    else:box(q,0,-.065,offset,.026,.026,.029,key,.004)
    box(q,.072,-.009,0,.043,.022,.116,plate,.007)
    for s,word in zip((1,-1),(on,off)):
        text(q,.072,-.021,.037*s,word,.015,white,.041,True)
        box(q,.071,-.021,.019*s,.033,.003,.002,metal_trim,0)
    text(q,.073,-.021,0,'RST' if index>=4 else '•',.0135,white,.04,True)
    text(p,.048,-.017,.084,f'{index+1:02}',.012,key,.033)

def flight_deck():
    box(I,0,-.26,.599,1.613,.754,.166,body,.032)
    box(I,0,-.592,.601,1.628,.147,.13,iron,.029)
    box(I,0,-.67,.626,1.496,.02,.029,trim,.008)
    for a in (-1,1):
        brace(I,a*.621,.012,.451,a*.597,-.562,.525)
        box(I,a*.787,-.302,.609,.059,.555,.076,seal,.017)
    lock=panel(pose(0,-.481,.734,65),1.174,.302,.08,plate)
    for j,(name,top,bottom) in enumerate([
        ('MASTER','ARM','SAFE'),('HEAT','FREE','LOCK'),('OVERLOAD','FREE','LOCK'),
        ('COUPLING','IN','OUT'),('BUS A','ON','OFF'),('BUS B','ON','OFF')]):
        protected(lock,(j-2.5)*.18+(j//2-1)*.017,name,j,top,bottom)
    for a in (-1,1):
        box(lock,a*.279,-.007,0,.005,.009,.224,trim,.001)
        p=panel(pose(a*.729,-.46,.737,62),.254,.333,.105)
        vents(p,-a*.079,-.003,.004,.041,.207,4)
        p=p@pose(a*.043)
        if a<0:
            dial(p,0,.048,'',.039,-54)
            text(p,0,-.003,.12,'STATION',.018,white,.11,True)
            toggle(p,0,-.063,'EXTEND')
        else:
            dial(p,0,.048,'',.039,24)
            text(p,0,-.003,.12,'CADENCE',.018,white,.11,True)
            toggle(p,0,-.063,'SALVO')
    strip=panel(pose(0,-.237,.764,49),1.468,.162,.133)
    keys(strip@pose(-.489,0,.016))
    cameras(strip@pose(.009,0,.014))
    keycap(strip,.353,.002,'QUERY',.124,.057)
    keycap(strip,.56,.002,'CAUTION',.151,.057,ochre)
    for x in (-.222,.258,.454):
        box(strip,x,-.004,0,.004,.008,.101,trim,0)
    return lock

def centre():
    box(I,0,.184,1.222,1.551,.307,1.07,body,.048)
    back(I,1.548,1.018,.335)
    primary=panel(pose(0,0,1.402),1.13,.674,.237)
    screen(primary,'camera_main',0,.058,.999,.45,True)
    screen(primary,'limit_line',0,-.255,.881,.051)
    for a in [-1,1]:
        vents(primary,a*.51,-.003,-.252,.052,.061,4)
        upright=panel(pose(a*.665,-.061,1.4,0,-a*14),.219,.666,.177)
        for i,(k,ang) in enumerate([('TRAVERSE',38),('SPEED',-26)] if a<0 else [('ELEV',8),('RATE',24)]):
            meter(upright,0,.163-i*.254,.095,k,ang)
            text(upright,0,-.002,.276-i*.254,{'SPEED':'RPM','RATE':'CADENCE','TRAVERSE':'AZIMUTH','ELEV':'ELEVATION'}[k],.017,white,.14,True)
        vents(upright,0,-.001,-.258,.119,.058,8)
        support(a*.664,.134,1.131)
        line(I,(a*.716,-.012,.527),(a*.716,-.012,1.725),.027,iron)
    mask=panel(pose(0,-.064,1.043,7),1.502,.091,.173)
    flags(mask@pose(0,0,.002)@Matrix.Diagonal((1.294,1,1.08,1)))
    for a in (-1,1):
        text(mask,a*.598,-.004,0,'KESTREL' if a<0 else 'CDC   03',.019,white,.188,True)
    for j in range(3):
        x=(j-1)*.468
        p=panel(pose(x,-.099-(.03 if j!=1 else 0),.894,12,-(j-1)*9),.46,.25,.166)
        meter(p,-.128,.007,.085,'TEMP',(4,43,-32)[j])
        meter(p,.128,.007,.085,'LIFE',(73,88,69)[j])
        text(p,0,-.004,.081,f'0{j+1}',.023,white,.048,True)
        for i,title in enumerate(['LOCK','STALL','RELOAD' if j==1 else 'READY']):
            tag(p,0,.028-i*.048,title,.081,None if i<2 else (lamp if j==1 else lime),.035)

def revision():
    centre()
    lock=flight_deck()
    if design=='S':
        exec((here/'grips.py').read_text('utf-8'),globals())
        hand_controls()
    else:stick_pair()
    for s in [-1,1]:
        p=pose(s*1.047,.006,1.198,0,-s*24)
        cabinet(p,s)
        wing(s)
    return lock


def wing(s):
    # Full-depth equipment cabinets close every joint down to the plinth.
    inner=pose(s*1.197,-.273,.658,62,-s*28)
    panel(inner,.589,.392,.148)
    if s<0:
        idplate(inner,0,.148,'01    /    SEARCH',.318)
        track(inner@pose(-.047,0,.019)@Matrix.Diagonal((.722,1,1,1)))
        for j,name in enumerate(('HAIL','WARN','VERIFY','ACCEPT')):
            keycap(inner,-.218+j*.092,-.098,name,.081)
        toggle(inner,.14,-.092,'KEEP')
    else:
        idplate(inner,0,.148,'02    /    CYCLE',.318)
        for j,name in enumerate(('SPEED','RELOAD','RETURN')):
            dial(inner,-.209+j*.139,.015,name,.038,angle=42-42*j)
        opt=panel(inner@pose(.215,-.006,.004),.136,.193,.018)
        toggle(opt,0,0,'AUTO',False)
        vents(inner,0,-.002,-.129,.242,.038,11)
    brace(I,.68*s,.141,.422,1.434*s,-.223,.58)
    box(I,1.053*s,.027,.381,.612,.37,.682,body,.035)
    tie=pose(1.423*s,-.146,1.166,0,-s*31)
    box(tie,0,.083,0,.246,.269,1.149,body,.026)
    box(tie,0,-.052,0,.134,.038,1.013,iron,.011)
    for j in range(-2,3):
        vents(tie,0,-.074,j*.192,.088,.146,5)
    box(tie,0,.024,-.798,.253,.36,.656,body,.027)
    box(tie,0,-.181,-.679,.246,.409,.112,body,.017)
    for j,(width,x,y,yaw) in enumerate([(.983,1.699,-.393,37),(.997,2.226,-1.154,73)]):
        base=pose(s*(x+.206),y-.056,0,0,-yaw*s)
        p=base@pose(z=1.166)
        spine(p,width,1.143,.235)
        # A full-depth lower enclosure carries the screen, switches and side cheeks.
        box(base,0,.109,.355,width-.056,.449,.685,body,.053)
        box(base,0,.124,.069,width-.013,.52,.138,iron,.024)
        box(base,0,-.119,.354,width-.141,.022,.456,plate,.009)
        vents(base,0,-.131,.314,width*.616,.203,16)
        grip(base,0,.49,.284)
        for a in (-1,1):
            box(base,a*(width*.5-.065),-.099,.357,.029,.09,.51,trim,.01)
        log=('weapons','hull')[j] if s==-1 else ('power','cooling')[j]
        page(p,(3 if s==-1 else 5)+j,log.upper()+'  /  LOG',.014,.791)
        screen(p,'log_'+log,0,.286,.791,.376)
        low=p@pose(0,-.013,-.249,4)
        surface=panel(low,.865,.421,.104)
        lip=panel(base@pose(0,-.258,.554,64),width-.065,.434,.096)
        box(base,0,-.463,.426,width-.069,.059,.084,seal,.021)
        for edge in (-1,1):
            brace(base,edge*.356,.027,.239,edge*.356,-.405,.419)
        if s==-1 and j==0:
            idplate(low,0,.143,'03    /    TRANSMISSION',.423)
            for i in range(4):
                meter(low,(i-1.5)*.195,.004,.087,'GEAR',71-i*15)
                toggle(low,(i-1.5)*.195,-.122,'GEAR '+str(i+1))
            toggle(lip,-.313,.056,'POLICY')
            keycap(lip,-.097,.055,'REPAIR',.141,.066)
            text(lip,.192,-.006,.112,'ENGAGED',.02,white,.152,True)
            box(lip,.192,-.013,.025,.16,.031,.105,ink,.01)
            text(lip,.192,-.032,.025,'3',.057,white,.126,True)
            grip(lip,0,-.156,.435)
        elif s==-1:
            idplate(low,0,.144,'04    /    DRIVE',.317)
            for i,label in enumerate(['MOTOR','OIL','MOTOR','OIL']):
                meter(low,(i-1.5)*.19,-.008,.088,label,[-11,8,-6,36][i])
            for a in [-1,1]:
                text(low,.196*a,-.003,-.143,'TRAVERSE' if a<0 else 'ELEVATION',.02,white,.25,True)
                box(low,.196*a,-.001,-.109,.294,.008,.004,trim,0)
            for i,label in enumerate(['POWER','RPM','INJECT']):
                dial(lip,-.301+i*.195,.061,label,.053,angle=37-31*i)
            toggle(lip,.284,.062,'REGULATE')
            grip(lip,0,-.156,.435)
        elif j==0:
            idplate(low,0,.146,'05    /    DISTRIBUTION',.398)
            meter(low,-.298,-.018,.099,'STORE',71)
            meter(low,-.078,-.018,.099,'DRIVE',9)
            for a in (0,1):
                q=low@pose(.143+a*.165,-.014,-.021)
                box(q,0,0,0,.152,.025,.247,body,.008)
                corners(q,.146,.231,-.016,.014)
                text(q,0,-.014,.034,'CD'[a],.04,white,.061,True)
                text(q,0,-.014,-.008,'BLANK',.018,white,.114)
                vents(q,0,-.015,-.063,.101,.039,7)
            idplate(lip,.052,.166,'LOAD   /   ISOLATION',.377)
            breakers(lip@pose(.061,0,.032)@Matrix.Diagonal((1.09,1,1.2,1)))
            grip(lip,0,-.136,.45)
        else:
            idplate(low,0,.138,'06    /    COOLING',.372)
            for a in (-1,1):
                meter(low,a*.162,-.036,.128,'LOOP °C' if a<0 else 'FLOW',-33 if a<0 else 45)
                vents(low,a*.352,-.004,-.033,.064,.172,5)
            dial(lip,-.223,.071,'PUMP',.056,41)
            dial(lip,0,.071,'FIRST',.056,-32)
            toggle(lip,.212,.071,'CROSS',False)
            grip(lip,0,-.136,.45)

