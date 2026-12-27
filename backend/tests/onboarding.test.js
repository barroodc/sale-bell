import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import vm from "node:vm";
import crypto from "node:crypto";

const code = fs.readFileSync(new URL("../onboarding/Code.gs", import.meta.url), "utf8");
const manifest = JSON.parse(fs.readFileSync(new URL("../onboarding/appsscript.json", import.meta.url)));
const initialTime = Date.parse("2026-12-25T18:00:00Z");
const allowed = "seller@example.invalid";
const saleSubject = "You made the sale for Sample Jacket";
const saleBody = "Great news—your item has sold!\nSold: $24.00\nShipping: $5.50";
function message(id, receipt, options={}) {
    return {id, internalDate:String(receipt), labelIds: options.labels||["INBOX"],
        payload:{mimeType:"text/plain",headers:[
            {name:"From",value:options.from||"notice@ebay.com"},
            {name:"Subject",value: options.subject||saleSubject},
            ...(!options.noDate?[{name:"Date",value:new Date(options.sent??receipt).toUTCString()}]:[]),
            ...(options.messageId?[{name:"Message-ID",value:options.messageId}]:[])
        ],body:{data:Buffer.from(options.body||saleBody).toString("base64url")}}};
}
function mock(messages=[], config={}) {
    let now=initialTime, active=allowed, effective=allowed, profile=allowed, status=200, locked=false;
    let requests=0, profiles=0, missingScopes=false, cloudStatus=200, cloudTotal=null, loseResponse=false;
    const props={SALEBELL_ALLOWED_ACCOUNT:allowed,SALEBELL_ALLOWED_GROUP:"EBAY",ADAFRUIT_IO_USERNAME:"test-user",
        ADAFRUIT_IO_KEY:"test-api-key",ADAFRUIT_IO_LIVE_FEED_KEY:"sale-bell-live-events",...config};
    const calls=[], queries=[], triggers=[], rows=[...messages], cloud=[], cloudReads=[];
    const store={
        getProperty:key=>props[key]??null,
        getProperties:()=>({...props}),
        setProperties:extra=>Object.assign(props,extra),
        deleteProperty:key=>delete props[key]
    };
    class Clock extends Date {
        constructor(...args){super(...(args.length?args:[now]));}
        static now(){return now;}
    }
    const context=vm.createContext({
        Date:Clock, console:{log(){}},
        PropertiesService:{getScriptProperties:()=>store},
        Session:{getActiveUser:()=>({getEmail:()=>active}),getEffectiveUser:()=>({getEmail:()=>effective})},
        Gmail:{Users:{
            getProfile:()=>{profiles++;return {emailAddress:profile};},
            Messages:{
                list:(_user,params)=>{
                    requests++;queries.push(params);
                    const lower=Number(params.q.match(/after:(\d+)/)?.[1]||0)*1000;
                    const upper=Number(params.q.match(/before:(\d+)/)?.[1]||9999999999)*1000;
                    const filtered=rows.filter(m=>+m.internalDate>=lower&&+m.internalDate<upper);
                    const offset=Number(params.pageToken||0),max=params.maxResults;
                    return {messages:filtered.slice(offset,offset+max).map(m=>({id:m.id})),
                        nextPageToken:offset+max<filtered.length?String(offset+max):undefined};
                },
                get:(_user,id)=>{requests++;const m=rows.find(m=>m.id===id);if(!m)throw Error("message not found");return m;},
                Attachments:{get(){throw Error("unexpected attachment");}}
            }
        }},
        LockService:{getScriptLock:()=>({tryLock(){if(locked)return false;locked=true;return true;},releaseLock(){locked=false;}})},
        Utilities:{
            formatDate:(date,tz)=>{const parts=new Intl.DateTimeFormat("en-CA",{timeZone:tz,year:"numeric",month:"2-digit"}).formatToParts(date);return parts.find(p=>p.type==="year").value+"-"+parts.find(p=>p.type==="month").value;},
            base64DecodeWebSafe:s=>[...Buffer.from(s,"base64url")],
            newBlob:b=>({getDataAsString:()=>Buffer.from(b).toString()}),
            DigestAlgorithm:{SHA_256:"sha256"},Charset:{UTF_8:"utf8"},
            computeDigest:(alg,s)=>[...crypto.createHash(alg).update(s).digest()]
        },
        UrlFetchApp:{fetch:(url,options)=>{
            if(options.method==="get"){
                cloudReads.push(url);
                assert.match(url,/\/sale-bell-live-events\/data\?limit=1000$/);
                assert.equal(options.headers["X-AIO-Key"],"test-api-key");
                return {getResponseCode:()=>cloudStatus,
                    getContentText:()=>JSON.stringify(cloud.map(event=>({value:JSON.stringify(event)}))),
                    getAllHeaders:()=>({"X-Pagination-Total":String(cloudTotal??cloud.length)})};
            }
            const event=JSON.parse(JSON.parse(options.payload).value);
            calls.push({url,event});
            if(status>=200&&status<300)cloud.push(event);
            if(loseResponse){loseResponse=false;throw Error("response lost");}
            return {getResponseCode:()=>status};
        }},
        ScriptApp:{
            AuthMode:{FULL:"FULL"},AuthorizationStatus:{REQUIRED:"REQUIRED"},
            getAuthorizationInfo:()=>({getAuthorizationStatus:()=>missingScopes?"REQUIRED":"NOT_REQUIRED"}),
            getProjectTriggers:()=>[...triggers],
            newTrigger:handler=>({timeBased(){return this;},everyMinutes(n){assert.equal(n,1);return this;},
                create(){const t={getHandlerFunction:()=>handler};triggers.push(t);return t;}}),
            deleteTrigger:t=>triggers.splice(triggers.indexOf(t),1)
        },
        HtmlService:{createHtmlOutput:s=>({value:s,setTitle(){return this;}}),
            createHtmlOutputFromFile:s=>({value:s,setTitle(){return this;},addMetaTag(){return this;}})}
    });
    vm.runInContext(code,context);
    return {context,props,calls,queries,rows,triggers,cloud,cloudReads,
        setCloudHTTP:s=>cloudStatus=s,setCloudTotal:n=>cloudTotal=n,loseResponse:()=>loseResponse=true,status:()=>context.getSetupStatus(),
        tick:()=>context.onboardingWorker_(),time:ms=>{now+=ms;},setHTTP:s=>status=s,
        setActive:a=>active=a,setEffective:a=>effective=a,setProfile:a=>profile=a,
        requests:()=>requests,profiles:()=>profiles,setMissingScopes:v=>missingScopes=v};
}
function preview(p) {p.context.beginSetup();p.tick();assert.equal(p.status().phase,"review");}
function approve(p){p.context.approveSetup();p.tick();}
const old=initialTime-86400000;

test("onboarding web app exposes only account-guarded endpoints and requests read-only Gmail",()=>{
    const p=mock();
    const publicFunctions=Object.keys(p.context).filter(k=>typeof p.context[k]==="function"&&k!=="Date"&&!k.endsWith("_"));
    assert.deepEqual(publicFunctions.sort(),["approvePoshmarkRepair","approveSetup","beginPoshmarkRepair","beginSetup","doGet","getSetupStatus","pauseSetup","resumeSetup"]);
    assert.equal(manifest.webapp.executeAs,"USER_ACCESSING");
    assert.ok(manifest.oauthScopes.includes("https://www.googleapis.com/auth/gmail.readonly"));
    assert.ok(!manifest.oauthScopes.some(scope=>scope.includes("gmail.modify")));
});
test("unknown account is blocked before Gmail scans or trigger creation",()=>{
    const p=mock([message("old",old)]);
    p.setActive("other@example.invalid");p.setEffective("other@example.invalid");
    for(const call of ["beginSetup","approveSetup","pauseSetup","resumeSetup","getSetupStatus","beginPoshmarkRepair","approvePoshmarkRepair"])
        assert.throws(()=>p.context[call](),/not available/);
    assert.equal(p.requests(),0);assert.equal(p.profiles(),0);assert.equal(p.triggers.length,0);
    assert.match(p.context.doGet().value,/unavailable/);
});
test("deployment identity and Gmail profile must match the approved account",()=>{
    const p=mock();
    p.setEffective("developer@example.invalid");
    assert.throws(()=>p.context.beginSetup(),/not available/);
    p.setEffective(allowed);p.setProfile("other@example.invalid");
    assert.throws(()=>p.context.beginSetup(),/does not match/);
    assert.equal(p.requests(),0);
    assert.equal(p.calls.length,0);
});
test("setup uses the live feed only and is disabled without explicit authorization",()=>{
    const wrong=mock([],{ADAFRUIT_IO_LIVE_FEED_KEY:"sale-bell-events"});
    assert.throws(()=>wrong.context.beginSetup(),/not configured/);
    const p=mock([message("old",old)]);
    p.tick();assert.equal(p.requests(),0);assert.equal(p.calls.length,0);
    assert.throws(()=>p.context.approveSetup(),/preview/);
    p.context.beginSetup();p.context.beginSetup();assert.equal(p.triggers.length,1);
    p.tick();assert.equal(p.status().phase,"review");assert.equal(p.status().preview.sale,1);
    assert.equal(p.status().preview.gross,24);assert.equal(p.calls.length,0);assert.equal(p.triggers.length,0);
    assert.equal(p.context.doGet().value,"Setup");
    assert.ok(p.queries[0].q.includes("from:ebay.com"));
    assert.ok(!p.queries[0].q.includes("from:poshmark.com"));
});
test("history import is quiet, preserves original date and new direct email follows live cutoff",()=>{
    const p=mock([message("old",old)]);
    preview(p);
    p.rows.push(message("new",initialTime+1000));
    approve(p);
    assert.equal(p.status().phase,"live");assert.equal(p.calls.length,1);
    assert.equal(p.calls[0].event.timestamp,new Date(old).toISOString());
    assert.equal(p.calls[0].event.historical,true);
    assert.match(p.calls[0].url,/\/sale-bell-live-events\/data$/);
    p.tick();assert.equal(p.calls.length,1);
    p.time(66000);p.tick();
    assert.equal(p.calls.length,2);assert.equal(p.calls[1].event.historical,false);
    assert.equal(p.calls[1].event.timestamp,new Date(initialTime+1000).toISOString());
    p.time(66000);p.tick();assert.equal(p.calls.length,2);
});
test("history cannot publish a modified or unapproved email",()=>{
    const p=mock([message("old",old)]);
    preview(p);
    p.rows[0]=message("old",old,{body:"Great news, your item has sold!\nSold: $99.00"});
    approve(p);
    assert.equal(p.status().phase,"blocked");assert.equal(p.calls.length,0);
});
test("historical preview rejects lookalike sender, forwarded samples and invalid dates",()=>{
    const p=mock([
        message("old",old),message("lookalike",old,{from:"notice@ebay.com.evil.invalid"}),
        message("forwarded",old,{subject:"Fwd: "+saleSubject}),
        message("no-date",old,{noDate:true}),
        message("sent",old,{labels:["SENT"]})
    ]);
    preview(p);assert.equal(p.status().preview.sale,1);
    assert.equal(p.status().preview.rejected,4);
});
test("historical preview deduplicates matching original notification IDs",()=>{
    const p=mock([message("old",old,{messageId:"<shared@example.invalid>"}),
        message("copy",old,{messageId:"<shared@example.invalid>"})]);
    preview(p);assert.equal(p.status().preview.sale,1);assert.equal(p.status().preview.duplicates,1);
    approve(p);assert.equal(p.calls.length,1);
});
test("delivered-after-activation copy of approved history is not published again",()=>{
    const p=mock([message("old",old,{messageId:"<shared@example.invalid>"})]);
    preview(p);approve(p);
    p.rows.push(message("copy",initialTime+1000,{messageId:"<shared@example.invalid>",sent:old}));
    p.time(66000);p.tick();assert.equal(p.calls.length,1);
});
test("a late delivered original notification retains its date and arrives silently",()=>{
    const p=mock([]);preview(p);approve(p);
    p.rows.push(message("late",initialTime+1000,{sent:old}));
    p.time(66000);p.tick();
    assert.equal(p.calls.length,1);assert.equal(p.calls[0].event.historical,true);
    assert.equal(p.calls[0].event.timestamp,new Date(old).toISOString());
});
test("failed publication waits before retry and uses the identical stable event identity",()=>{
    const p=mock([message("old",old)]);preview(p);
    p.setHTTP(429);approve(p);assert.equal(p.status().phase,"import");
    assert.equal(p.status().imported,0);assert.equal(p.calls.length,1);
    p.setHTTP(200);p.tick();assert.equal(p.calls.length,1);
    p.time(66000);p.tick();assert.equal(p.calls.length,2);
    assert.deepEqual(p.calls[0].event,p.calls[1].event);
    assert.equal(p.status().imported,1);assert.equal(p.status().phase,"live");
});
test("pausing removes the trigger and resumes at the saved cursor without replay",()=>{
    const p=mock(Array.from({length:13},(_,i)=>message("m"+i,old)));
    preview(p);approve(p);assert.equal(p.calls.length,12);
    p.context.pauseSetup();assert.equal(p.triggers.length,0);
    p.time(66000);p.tick();assert.equal(p.calls.length,12);
    p.context.resumeSetup();assert.equal(p.triggers.length,1);
    p.tick();assert.equal(p.calls.length,13);
    assert.equal(new Set(p.calls.map(c=>c.event.id)).size,13);
    assert.equal(p.status().phase,"live");
});
test("large preview resumes through Gmail pages; additional arrivals do not alter frozen queue",()=>{
    const p=mock(Array.from({length:105},(_,i)=>message("p"+i,old)));
    p.context.beginSetup();p.tick();assert.equal(p.status().phase,"preview");
    p.tick();assert.equal(p.status().phase,"review");assert.equal(p.status().preview.sale,105);
    p.rows.unshift(message("unreviewed",old));
    approve(p);
    for(let i=1;i<9;i++){p.time(66000);p.tick();}
    assert.equal(p.calls.length,105);assert.equal(p.status().phase,"live");
});
test("trigger cannot scan a different Gmail mailbox",()=>{
    const p=mock([message("old",old)]);p.context.beginSetup();
    p.setActive("");p.setEffective("different@example.invalid");
    assert.throws(()=>p.tick(),/authorization/);
    assert.equal(p.requests(),0);
    p.setEffective(allowed);p.tick();p.setActive(allowed);
    assert.equal(p.status().phase,"review");
});

test("setup rejects incomplete OAuth grants before requesting Gmail profile",()=>{
    const p=mock();
    p.setMissingScopes(true);
    assert.throws(()=>p.context.beginSetup(),/permissions/);
    assert.equal(p.profiles(),0);assert.equal(p.requests(),0);assert.equal(p.triggers.length,0);
});

const posh = {
    from:"team@poshmark.com", subject:'"Sample jacket" just sold to @buyer on Poshmark!',
    body:"You just sold your item! Item Price $16.00 Your Earnings $12.80"
};
const depop = {
    from:"sale@depop.com", subject:"You've made a sale on Depop!",
    body:"You've made a sale! Sale details: Sample trousers $13.00 Item price $13.00"
};
const vinted = {
    from:"no-reply@vinted.com", subject:"You sold an item on Vinted!",
    body:"A buyer has bought Sample shirt $22.50 We will transfer the buyer's payment"
};

test("resale and eBay imports isolate marketplace groups and publish to the same live feed",()=>{
    const rows=[message("posh",old,posh),message("depop",old,depop),message("vinted",old,vinted),message("ebay",old)];
    const resale=mock(rows,{SALEBELL_ALLOWED_GROUP:"RESALE"});
    const ebayAccount="ebay-seller@example.invalid";
    const ebay=mock(rows,{SALEBELL_ALLOWED_GROUP:"EBAY",SALEBELL_ALLOWED_ACCOUNT:ebayAccount});
    ebay.setActive(ebayAccount);ebay.setEffective(ebayAccount);ebay.setProfile(ebayAccount);
    preview(resale);preview(ebay);
    assert.equal(resale.status().group,"RESALE");
    assert.equal(resale.status().preview.sale,3);
    assert.equal(resale.status().preview.gross,51.5);
    assert.equal(ebay.status().group,"EBAY");
    assert.equal(ebay.status().preview.sale,1);
    assert.equal(ebay.status().preview.gross,24);
    assert.ok(resale.queries[0].q.includes("from:poshmark.com"));
    assert.ok(!resale.queries[0].q.includes("ebay.com"));
    assert.ok(ebay.queries[0].q.includes("from:ebay.com"));
    approve(resale);approve(ebay);
    const union=[...resale.calls,...ebay.calls];
    assert.equal(union.length,4);
    assert.equal(new Set(union.map(c=>c.event.platform)).size,4);
    assert.equal(new Set(union.map(c=>c.event.id)).size,4);
    assert.equal(new Set(union.map(c=>c.url)).size,1);
    assert.ok(union.every(c=>c.event.historical===true));
});

test("resale and eBay live scans cannot publish each other's events",()=>{
    const resale=mock([],{SALEBELL_ALLOWED_GROUP:"RESALE"});
    const ebay=mock([]);
    preview(resale);approve(resale);preview(ebay);approve(ebay);
    const rows=[message("new-posh",initialTime+1000,posh),message("new-ebay",initialTime+1000)];
    resale.rows.push(...rows);ebay.rows.push(...rows);
    resale.time(66000);ebay.time(66000);resale.tick();ebay.tick();
    assert.deepEqual(resale.calls.map(c=>c.event.platform),["poshmark"]);
    assert.deepEqual(ebay.calls.map(c=>c.event.platform),["ebay"]);
    assert.equal(resale.calls[0].event.historical,false);
    assert.equal(ebay.calls[0].event.historical,false);
});
test("an unconfigured or invalid group cannot scan messages or create a trigger",()=>{
    for(const value of [null,"ALL","ebay","__proto__"]){
        const p=mock([],{SALEBELL_ALLOWED_GROUP:value});
        assert.throws(()=>p.context.beginSetup(),/ALLOWED_GROUP/);
        assert.equal(p.requests(),0);assert.equal(p.triggers.length,0);
        assert.equal(p.calls.length,0);
    }
});
test("a group cannot change after preview starts",()=>{
    const p=mock([message("old",old)]);
    preview(p);
    p.props.SALEBELL_ALLOWED_GROUP="RESALE";
    assert.throws(()=>p.context.approveSetup(),/different marketplace group/);
    assert.throws(()=>p.tick(),/different marketplace group/);
    assert.equal(p.calls.length,0);
});

test("Poshmark order summary uses original timestamp and gross in history and live scans", () => {
    const title = "Sample Orange and Brown Blouse Women's S";
    const layout = {
        from:"notice@poshmark.com", subject:title + " just sold to @buyer on Poshmark!",
        body:"You just sold " + title + " on Poshmark. Please package your sale. " +
            "Order Date December 22, 2026 Tracking Number 123456789 " + title +
            " Size: S $13.00 Your Earnings (minus fee and taxes) $10.05 Tax $1.04",
        messageId:"<old-sale@example.invalid>"
    };
    const p = mock([message("history-posh",old,layout)], {SALEBELL_ALLOWED_GROUP:"RESALE"});
    preview(p); assert.equal(p.status().preview.gross,13);
    approve(p);
    assert.equal(p.calls.length,1);
    assert.equal(p.calls[0].event.amount,13);
    assert.equal(p.calls[0].event.timestamp,new Date(old).toISOString());
    assert.equal(p.calls[0].event.historical,true);
    p.rows.push(message("new-posh",initialTime+1000,{...layout,messageId:"<new-sale@example.invalid>"}));
    p.time(66000);p.tick();
    assert.equal(p.calls.length,2);
    assert.equal(p.calls[1].event.amount,13);
    assert.equal(p.calls[1].event.historical,false);
    assert.notEqual(p.calls[0].event.id,p.calls[1].event.id);
});

function repairFixture(){
    const p=mock([message("old-posh",old,posh), message("old-depop",old,depop)],{SALEBELL_ALLOWED_GROUP:"RESALE"});
    preview(p);approve(p);
    assert.equal(p.status().phase,"live");
    p.time(66000);
    return p;
}
function repairPreview(p){
    p.context.beginPoshmarkRepair();
    p.tick();
    assert.equal(p.status().repair.phase,"review");
}
const missingPosh={from:"team@poshmark.com",subject:"Sample skirt just sold to @buyer on Poshmark!",
    body:"You just sold Sample skirt on Poshmark. Order Date December 24, 2026 Tracking Number ABC123 Sample skirt Size: M $19.00 Your Earnings $15.20"};

test("Poshmark repair is account-guarded, resale-only and requires an active connection",()=>{
    const ebay=mock();preview(ebay);approve(ebay);
    assert.throws(()=>ebay.context.beginPoshmarkRepair(),/active resale/);
    assert.throws(()=>ebay.context.approvePoshmarkRepair(),/review/);
    assert.equal(ebay.cloudReads.length,0);
    const p=mock([],{SALEBELL_ALLOWED_GROUP:"RESALE"});
    assert.throws(()=>p.context.beginPoshmarkRepair(),/active resale/);
    assert.throws(()=>p.context.approvePoshmarkRepair(),/review/);
});
test("Poshmark repair previews only missing pre-cutoff sales and publishes silently after approval",()=>{
    const p=repairFixture();
    p.rows.push(message("missing",old,{...missingPosh,messageId:"<new@example.invalid>"}),
        message("copy",old,{...missingPosh,messageId:"<new@example.invalid>"}),
        message("other",old,vinted),
        message("forward",old,{...missingPosh,subject:"Fwd: "+missingPosh.subject}));
    const initial=JSON.stringify(p.status().preview);
    repairPreview(p);
    const r=p.status().repair;
    assert.equal(r.accepted,1);
    assert.equal(r.gross,19);
    assert.equal(r.month,"2026-12");assert.equal(r.monthSales,1);assert.equal(r.monthGross,19);
    assert.equal(r.existing,2);
    assert.equal(p.calls.length,2);
    assert.equal(p.status().phase,"live");
    assert.equal(p.triggers.length,1);
    p.context.approvePoshmarkRepair();p.tick();
    assert.equal(p.calls.length,3);
    const event=p.calls[2].event;
    assert.equal(event.platform,"poshmark");
    assert.equal(event.amount,19);
    assert.equal(event.timestamp,new Date(old).toISOString());
    assert.equal(event.historical,true);
    assert.ok(p.props["sb_approved_"+event.id]);
    assert.equal(p.status().repair.phase,"complete");
    assert.equal(p.status().repair.published,1);
    assert.equal(JSON.stringify(p.status().preview),initial);
    assert.equal(p.status().imported,2);
    assert.equal(p.status().live,0);
    p.context.beginPoshmarkRepair();p.time(66000);p.tick();
    assert.equal(p.calls.length,3);
});
test("Poshmark repair skips an existing cloud identity and never repairs post-cutoff activity",()=>{
    const p=repairFixture();
    const m=message("already",old,missingPosh);
    const event=p.context.setupDirectEvent_(m,initialTime,true,"RESALE");
    p.cloud.push(event);p.rows.push(m);
    // A post-cutoff message is handled by ordinary live sync, not repair.
    p.rows.push(message("new-posh",initialTime+1000,missingPosh));
    repairPreview(p);
    assert.equal(p.status().repair.accepted,0);
    assert.equal(p.status().repair.existing,2);
    assert.equal(p.status().live,1);
    assert.equal(p.calls.at(-1).event.historical,false);
    p.context.approvePoshmarkRepair();
    assert.equal(p.status().repair.phase,"complete");
});
test("Poshmark repair stops at changed approved content without publishing it",()=>{
    const p=repairFixture();
    p.rows.push(message("missing",old,missingPosh));
    repairPreview(p);
    p.rows[p.rows.length-1]=message("missing",old,{...missingPosh,body:missingPosh.body.replace("$19.00","$29.00")});
    p.context.approvePoshmarkRepair();p.tick();
    assert.equal(p.calls.length,2);
    assert.equal(p.status().repair.phase,"blocked");
    assert.equal(p.status().phase,"live");
});
test("Poshmark repair checks full cloud coverage before preview and again before publication",()=>{
    const p=repairFixture();
    p.rows.push(message("missing",old,missingPosh));
    p.context.beginPoshmarkRepair();
    p.setCloudTotal(1001);p.tick();
    assert.equal(p.status().repair.phase,"preview");
    assert.match(p.status().repair.issue,/temporarily unavailable/);
    assert.equal(p.calls.length,2);
    p.setCloudTotal(null);p.tick();
    assert.equal(p.status().repair.phase,"review");
    p.context.approvePoshmarkRepair();
    p.setCloudHTTP(503);p.tick();
    assert.equal(p.status().repair.phase,"import");assert.equal(p.calls.length,2);
    p.setCloudHTTP(200);p.tick();
    assert.equal(p.status().repair.phase,"complete");assert.equal(p.calls.length,3);
});
test("Poshmark repair retries a failed POST and does not republish after a lost successful response",()=>{
    const p=repairFixture();
    p.rows.push(message("missing",old,missingPosh));
    repairPreview(p);
    p.context.approvePoshmarkRepair();
    p.setHTTP(429);p.tick();
    assert.equal(p.status().repair.processed,0);
    assert.equal(p.cloud.length,2);
    p.setHTTP(200);p.time(66000);p.loseResponse();p.tick();
    assert.equal(p.cloud.length,3);
    assert.equal(p.status().repair.processed,0);
    p.time(66000);p.tick();
    assert.equal(p.status().repair.phase,"complete");
    assert.equal(p.status().repair.skipped,1);
    assert.equal(p.cloud.length,3);
    assert.equal(p.calls.length,4);
    assert.equal(p.calls[2].event.id,p.calls[3].event.id);
});
test("Poshmark repair blocks conflicting original IDs before approval",()=>{
    const p=repairFixture();
    p.rows.push(message("missing",old,{...missingPosh,messageId:"<conflict@example.invalid>"}),
        message("conflict",old,{...missingPosh,messageId:"<conflict@example.invalid>",body:missingPosh.body.replace("$19.00","$29.00")}));
    p.context.beginPoshmarkRepair();p.tick();
    assert.equal(p.status().repair.phase,"blocked");
    assert.throws(()=>p.context.approvePoshmarkRepair(),/review/);
    assert.equal(p.calls.length,2);
    assert.equal(p.status().phase,"live");
});
test("Poshmark repair resumes a paginated preview and pauses with the existing account",()=>{
    const p=repairFixture();
    p.rows.push(...Array.from({length:105},(_,i)=>message("missing-"+i,old,missingPosh)));
    p.context.beginPoshmarkRepair();p.tick();
    assert.equal(p.status().repair.phase,"preview");
    p.context.pauseSetup();p.tick();
    assert.equal(p.status().phase,"paused");
    p.context.resumeSetup();p.tick();
    assert.equal(p.status().repair.phase,"review");
    assert.equal(p.status().repair.accepted,105);
    assert.equal(p.calls.length,2);
    p.context.approvePoshmarkRepair();
    p.tick();
    assert.equal(p.status().repair.processed,12);
    p.tick();assert.equal(p.status().repair.processed,12);
    for(let i=0;i<8;i++){p.time(66000);p.tick();}
    assert.equal(p.status().repair.phase,"complete");
    assert.equal(p.status().repair.published,105);
    assert.equal(new Set(p.cloud.map(e=>e.id)).size,107);
});
