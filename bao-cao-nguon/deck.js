const { applyTheme } = require("/Users/lualua/.claude/skills/synced/d370f3cf-dd2f-41a7-af93-454efd7b78ff_007b316b-64a4-4cd4-8853-c810db45e8f1/pptx/scripts/apply_theme.js");
const P=require("pptxgenjs"),fs=require("fs");
const T={name:"Robot tren xe",headFontFace:"Calibri",bodyFontFace:"Calibri",colors:{dk1:"14203A",lt1:"FFFFFF",dk2:"0B1220",lt2:"EEF3FA",accent1:"0E7FA8",accent2:"35D6FF",accent3:"1C9E62",accent4:"E08A00",accent5:"D93A3A",accent6:"5B6B88",hlink:"0E7FA8",folHlink:"5B6B88"}};
const p=new P();p.layout="LAYOUT_WIDE";p.theme={headFontFace:T.headFontFace,bodyFontFace:T.bodyFontFace};p.title="Robot trợ lý ảo trên ô tô sử dụng ESP32";p.author="Nhóm 7";
const C=p.SchemeColor,S=p.ShapeType;
const ph=(name,type,x,y,w,h,o)=>({placeholder:{options:{name,type,x,y,w,h,margin:0,...o},text:""}});
const num={x:12.2,y:6.95,w:0.6,h:0.3,fontSize:11,color:C.accent6,align:"right"};
p.defineSlideMaster({title:"Bia",background:{color:C.text2},objects:[ph("title","title",0.8,3.0,11.7,1.5,{fontSize:44,bold:true,color:C.background1,valign:"top",align:"left"}),ph("body","body",0.8,4.75,11.7,2.1,{fontSize:18,color:C.background2,valign:"top"})]});
p.defineSlideMaster({title:"Noi dung",background:{color:C.background1},slideNumber:num,objects:[ph("title","title",0.6,0.45,12.1,0.85,{fontSize:34,bold:true,color:C.text1,valign:"middle",align:"left"}),{text:{text:"Nhóm 7 · Vạn vật kết nối",options:{x:0.6,y:6.95,w:5,h:0.3,fontSize:11,color:C.accent6,margin:0}}}]});
let sec;const section=t=>{p.addSection({title:t});sec=t};
const add=(m,title,notes)=>{const s=p.addSlide({masterName:m,sectionTitle:sec});s.addText(title,{placeholder:"title"});s.addNotes(notes);return s};
const txt=(s,t,x,y,w,h,o={})=>s.addText(t,{x,y,w,h,isTextBox:true,margin:0,fontSize:16,color:C.text1,valign:"top",...o});
const card=(s,x,y,w,h,fill=C.background2)=>s.addShape(S.roundRect,{x,y,w,h,rectRadius:0.12,fill:{color:fill},objectName:"Khung"});
const eyes=(s,x,y,k,c=C.accent2)=>[0,1].forEach(i=>s.addShape(S.roundRect,{x:x+i*k*1.3,y,w:k,h:k,rectRadius:k*0.24,fill:{color:c},objectName:"Mắt robot"}));
const size=f=>{const b=fs.readFileSync(f);return[b.readUInt32BE(16),b.readUInt32BE(20)]};
const img=(s,f,x,y,w,h,alt)=>{const[a,b]=size(f),k=Math.min(w/a,h/b);s.addImage({path:f,x:x+(w-a*k)/2,y:y+(h-b*k)/2,w:a*k,h:b*k,altText:alt})};
const list=(s,items,x,y,w,h,o={})=>txt(s,items.map((t,i)=>({text:t,options:{bullet:true,breakLine:i<items.length-1,paraSpaceAfter:8}})),x,y,w,h,o);

section("Mở đầu");
let s=add("Bia","Robot trợ lý ảo trên ô tô\nsử dụng ESP32","Chào cô và các bạn. Nhóm 7 trình bày đồ án robot trợ lý trên ô tô. Robot nói chuyện bằng tiếng Việt, chỉ đường và nhắc khi có nguy hiểm.");
eyes(s,0.8,0.9,1.5);
s.addText([{text:"Đồ án môn Vạn vật kết nối · Giảng viên: cô Nguyễn Phúc Hậu",options:{breakLine:true}},{text:"Trường Đại học Công nghệ Kỹ thuật Thành phố Hồ Chí Minh (HCMUTE)",options:{breakLine:true}},{text:" ",options:{breakLine:true,fontSize:8}},{text:"Nhóm 7: Nguyễn Anh Duy (trưởng nhóm, 25TX610002), Đỗ Minh Tâm (25TX810022), Phan Đặng Ngọc Trân (25TX810028)",options:{fontSize:16}}],{placeholder:"body"});

s=add("Noi dung","Người lái cần trợ lý không bắt họ rời mắt khỏi đường","Đặt vấn đề: thao tác điện thoại khi lái xe gây mất tập trung. Nhóm chọn một thiết bị nhỏ đặt trên táp lô, dùng bằng giọng nói. Bốn chức năng chính ở bên phải.");
card(s,0.6,1.65,4.6,4.9,C.text2);eyes(s,1.75,2.2,1);txt(s,"Chạm điện thoại để tìm đường hay tra thông tin làm người lái mất tập trung.",1.0,3.75,3.8,1.2,{color:C.background1,fontSize:18});txt(s,"Robot nghe, nói và chủ động nhắc.",1.0,5.35,3.8,0.8,{color:C.accent2,fontSize:20,bold:true});
[["Trò chuyện","Nói tiếng Việt, robot trả lời bằng giọng nói kèm cảm xúc"],["Dẫn đường","Bản đồ trên màn hình, đọc chỉ dẫn trước chỗ rẽ"],["Cảnh báo","Khoảng cách, tốc độ, lệch làn"],["Cấu hình qua web","Đổi Wi-Fi, mô hình AI, giọng đọc không cần nạp lại"]].forEach(([a,b],i)=>{const x=5.6+(i%2)*3.65,y=1.65+(i>>1)*2.55;card(s,x,y,3.4,2.3);txt(s,a,x+0.25,y+0.25,2.9,0.45,{fontSize:20,bold:true,color:C.accent1});txt(s,b,x+0.25,y+0.85,2.9,1.25)});

section("Thiết kế");
s=add("Noi dung","ESP32 lo thiết bị, máy chủ lo phần AI","ESP32 chỉ có khoảng 520 KB RAM nên không chạy được mô hình AI. Robot giữ một kết nối WebSocket với máy chủ. Whisper và giọng đọc chạy trên máy chủ, Claude Haiku là dịch vụ đám mây.");
const box=(x,y,w,h,t,l,f=C.background2,c=C.text1)=>{card(s,x,y,w,h,f);txt(s,t,x,y+0.2,w,0.4,{align:"center",bold:true,fontSize:20,color:c});txt(s,l,x+0.15,y+0.75,w-0.3,h-0.9,{align:"center",color:c})};
box(0.6,1.75,3.4,2.2,"ESP32 (robot)","Mắt, cảm ứng, bản đồ\nTrang cấu hình\nBluetooth (mạch thật)",C.text2,C.background1);box(5.0,1.75,3.4,2.2,"Máy chủ Python","Whisper: nghe\nEdge TTS: đọc\nCảnh báo lái xe");box(9.4,1.75,3.3,2.2,"Claude Haiku","Hiểu câu hỏi, trả lời\nChọn cảm xúc và cử chỉ");box(0.6,5.1,3.4,1.4,"Điện thoại","Mở trang cấu hình");box(5.0,5.1,3.4,1.4,"Trình duyệt","Mic, loa, camera khi giả lập");
const ar=(x,y,w,h,t,tx,ty)=>{s.addShape(S.line,{x,y,w,h,line:{color:C.accent1,width:2.25,beginArrowType:"triangle",endArrowType:"triangle"},objectName:"Kết nối"});txt(s,t,tx,ty,1.3,0.3,{fontSize:12,color:C.accent6,align:w?"center":"left"})};
ar(4.05,2.85,0.9,0,"WebSocket",3.85,2.45);ar(8.45,2.85,0.9,0,"HTTPS",8.25,2.45);ar(2.3,4.0,0,1.05,"HTTP",2.45,4.37);ar(6.7,4.0,0,1.05,"WebSocket",6.85,4.37);

s=add("Noi dung","Phần cứng gọn: một ESP32 và một màn hình cảm ứng","Màn hình dùng SPI, cảm ứng dùng I2C. Phải chọn ESP32 WROOM-32 vì dòng S3 và C3 không có Bluetooth Classic. Đèn nền nối thẳng 3V3 vì dòng có thể quá mức một chân GPIO.");
img(s,"wiring.png",0.6,1.5,7.2,5.3,"Sơ đồ nối dây ESP32 với màn hình ILI9341 cảm ứng");
[["ESP32 WROOM-32","Có Wi-Fi và Bluetooth Classic. Dòng S3, C3 không dùng được loa có mic qua HFP."],["Màn hình 2,8 inch","ILI9341 nối SPI, cảm ứng điện dung FT6206 nối I2C."],["Loa và mic","Bluetooth HFP trên mạch thật, trình duyệt khi giả lập."]].forEach(([a,b],i)=>{const y=1.6+i*1.75;card(s,8.2,y,4.5,1.55);txt(s,a,8.45,y+0.18,4,0.35,{bold:true,fontSize:18,color:C.accent1});txt(s,b,8.45,y+0.6,4.05,0.85,{fontSize:15})});

s=add("Noi dung","Nhóm tự viết micro, loa, camera cho Wokwi","Wokwi không có sẵn ba linh kiện này. Nhóm viết custom chip bằng C, mỗi chip có màn hình nhỏ. Chip nhận tín hiệu bật tắt từ ESP32. Nói rõ: âm thanh thật đi qua trình duyệt, chip chỉ hiện trạng thái.");
img(s,"wokwi.png",0.6,1.5,7.6,5.2,"Mạch robot đang chạy trên Wokwi");img(s,"chips.png",8.6,1.5,4.1,3.0,"Trạng thái tắt và bật của micro, loa, camera");
txt(s,"Cột trái là lúc tắt, hai cột phải là lúc hoạt động.",8.6,4.6,4.1,0.35,{fontSize:12,color:C.accent6});list(s,["Micro nhảy vạch khi robot nghe","Loa phát sóng khi robot nói","Camera hiện đường khi bật"],8.6,5.15,4.1,1.5);

section("Hiện thực");
s=add("Noi dung","Robot biểu lộ 18 cảm xúc và nhận chạm trên màn hình","Màn chính có hai lựa chọn: nói chuyện AI và bản đồ. Đôi mắt dựa trên thư viện mã nguồn mở esp32-eyes, nhóm sửa để vẽ lên màn hình màu. Khi nguy hiểm mắt chuyển đỏ.");
img(s,"man-hinh-robot.png",0.6,1.5,7.0,5.3,"Chín màn hình của robot");
[["18","cảm xúc của đôi mắt"],["6","cử chỉ: nháy mắt, nhìn, gật, lắc, ngủ"],["2","chế độ: nói chuyện AI và bản đồ"]].forEach(([a,b],i)=>{const y=1.6+i*1.75;txt(s,a,8.2,y,1.5,1.2,{fontSize:60,bold:true,color:C.accent1,align:"right",valign:"middle"});txt(s,b,9.95,y,2.75,1.2,{fontSize:18,valign:"middle"})});

s=add("Noi dung","Một lượt hội thoại đi qua bốn bước","Người dùng chạm Nói, nói xong chạm lần nữa. Whisper chuyển giọng nói thành chữ trong khoảng 1,3 giây. Claude trả về JSON gồm câu trả lời, cảm xúc và cử chỉ. Có thể chạm để ngắt lời.");
[["1","Nghe","Chạm nút Nói, mic thu âm"],["2","Nhận dạng","Whisper đổi tiếng Việt thành chữ, khoảng 1,3 giây"],["3","Suy nghĩ","Claude Haiku nhận câu hỏi kèm trạng thái xe"],["4","Trả lời","Đọc thành tiếng, mắt đổi cảm xúc"]].forEach(([n,a,b],i)=>{const x=0.6+i*3.1;card(s,x,1.65,2.8,2.5);s.addShape(S.ellipse,{x:x+0.25,y:1.9,w:0.55,h:0.55,fill:{color:C.accent1},objectName:"Số bước"});txt(s,n,x+0.25,1.9,0.55,0.55,{align:"center",valign:"middle",bold:true,color:C.background1,fontSize:18});txt(s,a,x+0.95,1.9,1.75,0.55,{bold:true,fontSize:20,valign:"middle"});txt(s,b,x+0.25,2.7,2.35,1.3)});
card(s,0.6,4.55,7.2,2.05,C.text2);txt(s,'{"reply": "Còn ba cây số nữa là tới Landmark 81.",\n "emotion": "Happy",\n "action": "nod"}',0.95,4.8,6.6,1.55,{fontFace:"Courier New",fontSize:13,color:C.accent2,valign:"middle"});
txt(s,"Claude trả lời theo khuôn JSON cố định",8.2,4.65,4.5,0.75,{bold:true,fontSize:18,color:C.accent1});txt(s,"Robot luôn đọc được cảm xúc và cử chỉ để điều khiển đôi mắt.",8.2,5.5,4.5,1);

s=add("Noi dung","Bản đồ dẫn đường chạy không cần mạng","Dữ liệu đường lấy từ OpenStreetMap, rút gọn rồi nhúng vào chương trình. Trình diễn chạy nhanh gấp 3 lần. Đây là tuyến cố định, không dùng GPS.");
img(s,"map.png",0.6,1.5,7.6,5.2,"Màn hình bản đồ đang chạy trên Wokwi");txt(s,"4,2 km",8.6,1.6,4.1,1.0,{fontSize:56,bold:true,color:C.accent1});txt(s,"từ Nhà thờ Đức Bà tới Landmark 81",8.6,2.7,4.1,0.7,{fontSize:18});list(s,["Đường thật từ OpenStreetMap","Đọc chỉ dẫn trước mỗi chỗ rẽ","AI biết vị trí nên trả lời được “còn bao xa”","Trình diễn nhanh gấp 3 lần thực tế"],8.6,3.8,4.1,2.8);

s=add("Noi dung","Camera cảnh báo khi xe quá gần, lệch làn hay quá tốc độ","Nói rõ với cô: video là thật, còn tốc độ, khoảng cách, làn đường là số giả lập theo kịch bản 49 giây. Bảng khoảng cách lấy theo Điều 11 Thông tư 38/2024.");
img(s,"trang-camera.png",0.6,1.5,7.2,4.3,"Trang camera báo quá gần xe trước");txt(s,"Video thật, số liệu giả lập theo kịch bản. Hội thoại trong ảnh là câu mẫu.",0.6,5.95,7.2,0.5,{fontSize:13,color:C.accent6});
s.addChart(p.ChartType.bar,[{name:"Khoảng cách tối thiểu (m)",labels:["60","60–80","80–100","100–120"],values:[35,55,70,100]}],{x:8.1,y:1.5,w:4.7,h:4.4,barDir:"col",chartColors:[T.colors.accent1],barGapWidthPct:55,showTitle:true,title:"Khoảng cách tối thiểu (m) theo tốc độ (km/h)",titleFontSize:14,titleFontFace:"+mn-lt",titleColor:C.text1,showValue:true,dataLabelPosition:"outEnd",dataLabelFontSize:14,dataLabelFontFace:"+mn-lt",dataLabelColor:C.text1,catAxisLabelFontSize:12,catAxisLabelFontFace:"+mn-lt",catAxisLabelColor:C.text1,valAxisHidden:true,valGridLine:{style:"none"},catGridLine:{style:"none"},showLegend:false});
txt(s,"Nguồn: Điều 11 Thông tư 38/2024/TT-BGTVT",8.2,5.95,4.5,0.5,{fontSize:13,color:C.accent6});

section("Kết quả");
s=add("Noi dung","Hệ thống chạy được trên Wokwi, nối tới máy chủ AI","Các số liệu đo được khi kiểm thử. Bluetooth mới biên dịch được, chưa thử trên phần cứng. Nếu tài khoản Claude đã nạp tiền thì trình diễn hội thoại thật ở đây.");
[["18/18","bài kiểm thử tự động của máy chủ đạt"],["1,3 giây","Whisper nhận dạng một câu ngắn"],["204 KB","RAM còn trống khi chạy trên Wokwi"]].forEach(([a,b],i)=>{const x=0.6+i*4.15;card(s,x,1.65,3.8,2.2);txt(s,a,x+0.25,1.85,3.3,1,{fontSize:46,bold:true,color:C.accent1,valign:"middle"});txt(s,b,x+0.25,2.95,3.3,0.75)});
const cell=(t,o={})=>({text:t,options:{fontSize:15,color:C.text1,valign:"middle",...o}}),ok={color:C.accent3,bold:true},no={color:C.accent4,bold:true};
s.addTable([["Cảm ứng, bản đồ, trang cấu hình trên Wokwi","Chạy được",ok],["Nói tiếng Việt qua mic của trình duyệt","Chạy được",ok],["Cảnh báo camera trên robot và trang web","Chạy được",ok],["Câu trả lời thật từ Claude","Chờ nạp tài khoản API",no],["Loa và mic Bluetooth trên mạch thật","Chưa thử phần cứng",no]].map(([a,b,o])=>[cell(a),cell(b,o)]),{x:0.6,y:4.2,w:12.1,colW:[8.6,3.5],rowH:0.48,border:{type:"solid",pt:0.75,color:"D5DDEA"}});

s=add("Noi dung","Bước tiếp theo là mạch thật và nhận diện thật","Trình bày thẳng các hạn chế, rồi hướng phát triển tương ứng.");
[["Hạn chế hiện tại",["Chưa ráp mạch thật, chưa đo chất lượng Bluetooth","Số liệu camera theo kịch bản","Bản đồ có một tuyến cố định","Mạng nội bộ chưa mã hoá, trang cấu hình chưa có đăng nhập"],C.background2,C.accent4,C.text1],["Hướng phát triển",["Ráp mạch, đo độ trễ và âm thanh","Nhận diện xe và làn đường bằng mô hình trên máy chủ","Thêm GPS và tìm đường tự do","Từ khoá đánh thức, mã hoá kết nối"],C.text2,C.accent2,C.background1]].forEach(([a,l,f,c,t],i)=>{const x=0.6+i*6.2;card(s,x,1.65,5.9,4.9,f);txt(s,a,x+0.4,2.0,5.1,0.5,{fontSize:22,bold:true,color:c});list(s,l,x+0.4,2.85,5.1,3.4,{fontSize:18,color:t})});

s=add("Bia","Cảm ơn cô và các bạn đã lắng nghe","Chuyển sang trình diễn: mở Wokwi, chọn Nói chuyện AI, hỏi còn bao xa; mở Bản đồ; bật camera giả lập.");
eyes(s,0.8,0.9,1.5);s.addText([{text:"Trình diễn: trò chuyện, bản đồ, camera hành trình",options:{breakLine:true}},{text:"Nhóm 7 sẵn sàng trả lời câu hỏi"}],{placeholder:"body"});
(async()=>{await p.writeFile({fileName:"deck.pptx"});await applyTheme("deck.pptx",T)})();
