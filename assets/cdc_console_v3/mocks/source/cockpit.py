"""The fourth study keeps the primary display, thermal silhouette and scope on distinct planes."""
def cabinet(t,a):
    spine(t,.613,1.099)
    if a<0:
        scope(t,0,.271,.208)
        tag(t,0,.011,'TRACK',.235,lime,.036)
        screen(t,'contact',-.023,-.191,.416,.222)
        page(t@pose(-.024,0,0),1,'CONTACT',-.396,.427)
    else:
        screen(t,'thermal',.023,.307,.416,.322)
        idplate(t,.012,.047,'THERMAL',.297)
        for i,bus in enumerate('AB'):
            x=-.128+i*.256
            sub=t@pose(x,-.004,-.236)
            box(sub,0,-.008,0,.24,.021,.442,body,.009)
            text(sub,-.057,-.023,.185,bus,.027,white,.053,True)
            tag(sub@pose(0,-.021,0),.035,.185,'TRIP',.106,None,.032)
            for j,k in enumerate(('LOAD','BUS °C')):
                meter(sub@pose(0,-.02,0),0,.061-.183*j,.088,k,((35,-47),(7,-29))[i][j])
    return t

def flight_deck():
    box(I,0,-.26,.599,1.613,.754,.166,body,.032)
    box(I,0,-.592,.601,1.628,.147,.13,iron,.029)
    box(I,0,-.67,.626,1.496,.02,.029,trim,.008)
    for a in (-1,1):
        brace(I,a*.621,.012,.451,a*.597,-.562,.525)
        box(I,a*.787,-.302,.609,.059,.555,.076,seal,.017)
    lock=panel(pose(0,-.431,.721,60),1.032,.281,.08,plate)
    for j,(name,top,bottom) in enumerate([
        ('MASTER','ARM','SAFE'),('HEAT','FREE','LOCK'),('OVERLOAD','FREE','LOCK'),
        ('COUPLING','IN','OUT'),('BUS A','ON','OFF'),('BUS B','ON','OFF')]):
        guarded_contact(lock@Matrix.Diagonal((.86,1,.96,1)),(j-2.5)*.18+(j//2-1)*.017,name,j,top,bottom)
    for a in (-1,1):
        box(lock,a*.241,-.007,0,.005,.009,.224,trim,.001)
        # Keep the projection of each grip over an unpopulated palm rest.
        wrist=pose(a*.738,-.49,.664,76)
        box(wrist,0,.017,0,.42,.083,.256,body,.024)
        box(wrist,0,-.025,.002,.364,.044,.202,seal,.022)
        for j in range(6):
            box(wrist,0,-.048,.062-j*.025,.311,.004,.004,wire,.001)
        p=panel(pose(a*.832,-.27,.752,45,-a*14),.309,.193,.121)
        dial(p,-a*.06,.019,'STATION' if a<0 else 'CADENCE',.036, -54 if a<0 else 24)
        toggle(p,a*.067,.012,'EXTEND' if a<0 else 'SALVO')
    strip=panel(pose(0,-.232,.768,54),1.384,.15,.133)
    keys(strip@pose(-.489,0,.016))
    cameras(strip@pose(.009,0,.014))
    keycap(strip,.353,.002,'QUERY',.124,.057)
    keycap(strip,.55,.002,'CAUTION',.13,.057,ochre)
    for x in (-.222,.258,.454):
        box(strip,x,-.004,0,.004,.008,.101,trim,0)
    return lock

def centre():
    box(I,0,.184,1.222,1.551,.307,1.07,body,.048)
    back(pose(z=1.222) if design=='P' else I,1.548,1.018,.335)
    primary=panel(pose(0,.007,1.402),1.005,.674,.237)
    window=screen(primary,'camera_main',0,.06,.896,.447)
    box(primary,0,-.044,.317,.979,.118,.019,trim,.007)
    box(primary,0,-.044,.334,.999,.134,.017,body,.007)
    screen(primary,'limit_line',.213,-.251,.451,.048)
    cont=primary@pose(-.273,-.008,-.248)
    box(cont,0,-.002,0,.402,.017,.131,body,.006)
    if design=='P':
        keycap(cont,-.149,0,'GRID',.079,.051,key)
        keycap(cont,-.054,0,'PANE',.079,.051,knob)
        dial(cont,.047,.011,'',.029,angle=22)
        text(cont,.047,-.014,-.043,'PAGE',.019,white,.081,True)
        magnification_switch(cont,.146,.011)
    else:
        keycap(cont,-.132,0,'GRID',.081,.051,key)
        keycap(cont,-.035,0,'PANE',.081,.051,knob)
        dial(cont,.14,.002,'',.03,angle=22)
        text(cont,.054,-.013,.003,'PAGE',.016,white,.066,True)
    for a in [-1,1]:
        upright=panel(pose(a*.612,.016,1.397,0,-a*6),.208,.676,.177)
        for i,(k,ang) in enumerate([('TRAVERSE',38),('SPEED',-26)] if a<0 else [('ELEV',8),('RATE',24)]):
            meter(upright,0,.163-i*.254,.088,k,ang)
            text(upright,0,-.002,.276-i*.254,{'SPEED':'RPM','RATE':'CADENCE','TRAVERSE':'AZIMUTH','ELEV':'ELEVATION'}[k],.017,white,.14,True)
        vents(upright,0,-.001,-.258,.119,.058,8)
        support(a*.664,.134,1.131)
        line(I,(a*.706,.063,.527),(a*.706,.063,1.725),.027,iron)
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
    exec((here/'controls.py').read_text('utf-8'),globals())
    if design in ('U','V','P'):
        exec((here/'industrial.py').read_text('utf-8'),globals())
    hand_controls()
    for s in [-1,1]:
        p=pose(s*1.026,-.036,1.216,0,-s*19)
        cabinet(p,s)
        wing(s)
    return lock


def wing(s):
    # Full-depth equipment cabinets close every joint down to the plinth.
    inner=pose(s*1.318,-.331,.635,62,-s*32)
    panel(inner,.565,.37,.148)
    if s<0:
        idplate(inner,0,.135,'RADAR',.214)
        dial(inner,-.195,.014,'MODE',.032,angle=39)
        dial(inner,-.078,.014,'SCALE',.032,angle=24)
        toggle(inner,.034,.011,'ARC')
        dial(inner,.142,.011,'',.032,angle=-24)
        x,z=(.163,.085) if design=='P' else ((.17,.094) if design=='V' else (.142,.08))
        text(inner,x,-.002,z,'SWEEP',.016,white,.09,True)
        for j,name in enumerate(('HAIL','WARN','VERIFY','ACCEPT')):
            keycap(inner,-.211+j*.093,-.103,name,.079)
        toggle(inner,.122,-.104,'')
        x,z=(.149,-.057) if design in ('V','P') else (.183,-.105)
        text(inner,x,-.002,z,'KEEP',.016,white,.059,True)
    else:
        idplate(inner,0,.135,'CYCLE',.248)
        for j,name in enumerate(('SPEED','RELOAD','RETURN')):
            dial(inner,-.168+j*.119,.012,name,.035,angle=42-42*j)
        opt=panel(inner@pose(.19,-.006,.004),.119,.177,.018)
        toggle(opt,0,0,'AUTO',False)
        vents(inner,0,-.002,-.129,.242,.038,11)
    brace(I,.68*s,.141,.422,1.434*s,-.223,.58)
    box(I,1.053*s,.027,.381,.612,.37,.682,body,.035)
    tie=pose(1.454*s,-.143,1.166,0,-s*31)
    box(tie,0,.083,0,.315,.269,1.149,body,.026)
    box(tie,0,-.052,0,.134,.038,1.013,iron,.011)
    for j in range(-2,3):
        vents(tie,0,-.074,j*.192,.088,.146,5)
    box(tie,0,.024,-.798,.253,.36,.656,body,.027)
    box(tie,0,-.181,-.679,.314,.409,.112,body,.017)
    for j,(width,x,y,yaw) in enumerate([(.983,1.699,-.393,37),(.997,2.226,-1.154,73)]):
        base=pose(s*(x+.287),y-.071,0,0,-yaw*s)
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
        page(p,(2 if s==-1 else 4)+j,log.upper()+'  /  LOG',.014,.791)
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
            if design=='P':gear_drum(lip@pose(.192,-.003,.025))
            else:text(lip,.192,-.032,.025,'3',.057,white,.126,True)
            grip(lip,0,-.156,.435)
        elif s==-1:
            idplate(low,0,.144,'04    /    DRIVE',.317)
            for i,label in enumerate(['MOTOR','OIL','HYD','MOTOR','OIL']):
                meter(low,(i-2)*.16,-.008,.077,label,[-11,8,82,-6,36][i])
            for a in [-1,1]:
                text(low,.24*a,-.003,-.143,'TRAVERSE' if a<0 else 'ELEVATION',.02,white,.25,True)
                box(low,.24*a,-.001,-.109,.294,.008,.004,trim,0)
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
            idplate(low,0,-.165,'LOAD   /   ISOLATION',.382)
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


def guarded_contact(t,x,label,index,on,off):
    # Physical surrounds, embossed legends and the lever position distinguish each family.
    p=t@pose(x,-.004,0)
    box(p,0,0,0,.157,.014,.241,cover,.005)
    box(p,0,-.009,0,.147,.009,.229,plate,.004)
    box(p,0,-.016,-.09,.138,.007,.035,seal,.003)
    side=-1 if index>2 else 1
    text(p,-.013*side,-.021,-.089,label,.0165,white,.097,True)
    for a in (-1,1):
        for b in (-1,1):bolt(p,.068*a,.105*b,-.015,.004)
    q=p@pose(-.022*side,-.018,.012)
    g=red if index in (0,1) else (ochre if index in (2,3) else knob)
    box(q,0,-.003,0,.086,.012,.131,ink,.005)
    cyl(q,0,-.018,0,.026,.026,metal_trim,6)
    cyl(q,0,-.029,0,.017,.01,seal)
    for edge in [-1,1]:
        box(q,edge*.039,-.029,0,.008,.061,.125,g,.004)
        box(q,edge*.039,-.059,.024,.009,.012,.077,g,.004)
    line(q,(-.046,-.042,.061),(.046,-.042,.061),.009,iron)
    for j in range(4):
        line(q,(-.034+j*.021,-.042,.061),(-.024+j*.021,-.042,.061),.0092,g)
    # Lifted covers have a hinge pin and the same knurled catch as closed covers.
    cover_angle=0 if design=='P' else (109 if index in (0,4) else 0)
    lid=q@pose(0,-.042,.061,-cover_angle)
    if design=='P':lid_start=len(created)
    for s in (-1,1):
        box(lid,s*.032,0,-.059,.008,.014,.116,g,.003)
    box(lid,0,0,-.113,.071,.017,.016,g,.003)
    for j in range(3):
        box(lid,(j-1)*.019,-.009,-.113,.006,.005,.016,iron,.001)
    if design=='P':lever_start=len(created)
    offset=0 if design=='P' else (-.022 if index in (1,2) else .022)
    line(q,(0,-.028,0),(0,-.067,offset),.008,silver)
    if index<2:box(q,0,-.068,offset,.034,.022,.017,key,.005)
    elif index<4:cyl(q,0,-.066,offset,.015,.023,key,12)
    else:box(q,0,-.065,offset,.026,.026,.029,key,.004)
    if design=='P':contact_parts(index,q,lid,created[lid_start:lever_start],created[lever_start:])
    box(q,.072*side,-.009,0,.043,.022,.116,plate,.007)
    for s,word in zip((1,-1),(on,off)):
        text(q,.072*side,-.021,.037*s,word,.015,white,.041,True)
        box(q,.071*side,-.021,.019*s,.033,.003,.002,metal_trim,0)
    text(q,.073*side,-.021,0,'RST' if index>=4 else '•',.0135,white,.04,True)
    text(p,.053*side,-.023,-.089,f'{index+1:02}',.010,knob,.023)

