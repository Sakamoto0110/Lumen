"""Chair controls in the third Kestrel illustration. No game logic or physical internals."""
def hand_controls():
    for s in (-1,1):
        x=.432*s
        # Twin outboard rests extend from the same rail as the cushion.
        beam=pose(s*.356,-1.045,.641,0,-s*19)
        box(beam,0,0,0,.097,.423,.062,iron,.018)
        box(beam,0,-.019,.034,.108,.328,.026,body,.011)
        box(beam,0,-.016,.056,.101,.30,.034,seal,.014)
        box(beam,s*.048,-.025,.014,.008,.348,.008,trim,.003)
        base=pose(x,-.811,.692,90)
        box(base,0,.034,-.023,.154,.087,.228,body,.02)
        box(base,0,.003,-.02,.152,.029,.214,iron,.013)
        box(base,0,-.011,-.02,.14,.012,.198,plate,.005)
        corners(base,.144,.169,-.021,.012)
        if s<0:
            box(base,0,-.023,0,.058,.009,.136,seal,.004)
            for a in [-1,1]:
                for i in range(7):
                    box(base,.042*a,-.018,-.058+.019*i,.012 if i in (0,6) else .006,.002,.002,white,0)
                line(base,(a*.027,-.027,-.058),(a*.027,-.027,.058),.004,metal_trim)
            text(base,0,-.018,-.095,'BRAKE',.011,white,.085,True)
        else:
            cyl(base,0,-.018,0,.055,.014,iron)
            cyl(base,0,-.029,0,.047,.011,metal_trim)
            text(base,0,-.021,-.094,'AZ  /  EL',.012,white,.088,True)
        for i in range(5):
            cyl(base,0,-.035-i*.006,0,.043-.004*i,.01,wire if i%2 else ink,32)
        line(I,(x,-.811,.747),(x,-.794,.799),.018,metal_trim,20)
        h=pose(x,-.794,.812,8,-s*16)
        # Rubber ribs and a flared palm heel distinguish a movable grip from a panel switch.
        box(h,0,0,-.042,.076,.081,.023,iron,.011)
        box(h,0,0,-.031,.065,.073,.014,knob,.006)
        box(h,0,0,.017,.054,.061,.109,seal,.023)
        for i in range(5):
            box(h,0,-.001,-.016+i*.013,.055,.063,.006,wire,.0028)
        for a in [-1,1]:
            side=h@pose(a*.026,-.003,.018,0,90*a)
            box(side,0,-.002,0,.025,.005,.078,seal,.002)
            box(side,0,-.005,0,.008,.002,.063,iron,.001)
        box(h,0,-.004,.059,.064,.076,.019,iron,.009)
        if s<0:
            box(h,0,-.004,.08,.091,.067,.045,body,.011)
            box(h,0,-.036,.08,.081,.012,.034,ink,.005)
            text(h,0,-.043,.08,'BRAKE',.0125,white,.066,True)
            cap=h@pose(0,-.002,.102,90)
            box(cap,0,-.002,0,.085,.012,.056,knob,.005)
            for i in range(4):
                box(cap,0,-.01,.012-i*.008,.064,.004,.003,seal,.001)
            line(h,(-.045,-.027,.101),(.045,-.027,.101),.005,trim)
        else:
            box(h,0,-.004,.081,.077,.083,.052,body,.013)
            box(h,0,-.046,.082,.069,.009,.035,seal,.004)
            text(h,0,-.052,.082,'MAIN',.012,white,.05,True)
            # An index paddle is visible on the far face in the grip study.
            rear=h@pose(0,.037,.043,0,180)
            box(rear,0,-.006,0,.047,.023,.067,ink,.009)
            box(rear,0,-.018,-.002,.043,.019,.055,ochre,.009)
            box(rear,0,-.029,.001,.035,.008,.044,mat('F59D22',.26),.004)
            for i in [-1,0,1]:
                box(rear,0,-.034,-.011+i*.005,.029,.003,.0017,iron,.0005)
            text(rear,0,-.034,.009,'FIRE',.008,ink,.031,True)
            for a in [-1,1]:
                side=h@pose(a*.038,-.001,.081,0,90*a)
                box(side,0,-.001,0,.057,.007,.028,plate,.003)
                text(side,0,-.005,0,'PRIMARY',.0075,white,.047,True)
                for i in [-1,1]:
                    bolt(side,i*.029,.012,-.005,.0024)
            # Secondary is a reserved, unlit game input shown with its cover down.
            cap=h@pose(0,-.006,.104,90)
            box(cap,0,-.002,0,.074,.01,.075,ink,.005)
            cyl(cap,0,-.009,0,.022,.01,wire)
            box(cap,0,-.016,0,.065,.015,.069,red,.006)
            box(cap,0,-.025,-.009,.054,.005,.019,seal,.002)
            text(cap,0,-.028,-.008,'INOP',.009,white,.038,True)
            text(cap,0,-.024,.013,'MSL / TORP',.0078,white,.054,True)
            line(cap,(-.035,-.012,.034),(.035,-.012,.034),.006,iron)
            for j in (-1,1):
                line(cap,(j*.018,-.012,.034),(j*.033,-.012,.034),.0066,silver)
            for i in range(4):
                box(cap,(i-1.5)*.011,-.024,-.026,.006,.003,.008,ochre,0,roll=25)

