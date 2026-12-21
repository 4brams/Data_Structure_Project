from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

OUT = r"D:\School\#課程\資料結構\Project\SatNOGS_多重索引觀測資料庫.pptx"
prs = Presentation()
prs.slide_width = Inches(13.333)
prs.slide_height = Inches(7.5)

NAVY = RGBColor(15,23,42)
WHITE = RGBColor(248,250,252)
LIGHT = RGBColor(226,232,240)
MUTED = RGBColor(148,163,184)
CYAN = RGBColor(6,182,212)
BLUE = RGBColor(37,99,235)
TEAL = RGBColor(20,184,166)
ORANGE = RGBColor(245,158,11)
GREEN = RGBColor(34,197,94)
CARD = RGBColor(30,41,59)

def bg(slide):
    slide.background.fill.solid()
    slide.background.fill.fore_color.rgb = NAVY

def text(slide, s, x,y,w,h, size=18, color=WHITE, bold=False, align=PP_ALIGN.LEFT, font="Microsoft JhengHei", valign=MSO_ANCHOR.TOP):
    box = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf=box.text_frame; tf.clear(); tf.word_wrap=True; tf.vertical_anchor=valign
    p=tf.paragraphs[0]; p.text=s; p.alignment=align
    p.font.name=font; p.font.size=Pt(size); p.font.bold=bold; p.font.color.rgb=color
    return box

def title(slide, heading, kicker):
    text(slide,kicker.upper(),0.65,0.25,12,0.28,10,CYAN,True)
    text(slide,heading,0.65,0.58,12,0.62,27,WHITE,True)
    line=slide.shapes.add_shape(MSO_SHAPE.RECTANGLE, Inches(.65), Inches(1.25), Inches(1), Inches(.05))
    line.fill.solid(); line.fill.fore_color.rgb=CYAN; line.line.fill.background()

def card(slide,x,y,w,h,heading,body,accent=CYAN):
    sh=slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE,Inches(x),Inches(y),Inches(w),Inches(h))
    sh.fill.solid(); sh.fill.fore_color.rgb=CARD; sh.line.color.rgb=RGBColor(71,85,105)
    bar=slide.shapes.add_shape(MSO_SHAPE.RECTANGLE,Inches(x),Inches(y),Inches(.08),Inches(h))
    bar.fill.solid(); bar.fill.fore_color.rgb=accent; bar.line.fill.background()
    text(slide,heading,x+.22,y+.16,w-.35,.38,16,WHITE,True)
    text(slide,body,x+.22,y+.62,w-.38,h-.74,13,LIGHT)

def bullets(slide,items,x=0.75,y=1.55,w=5.7,h=4.9,size=17):
    box=slide.shapes.add_textbox(Inches(x),Inches(y),Inches(w),Inches(h))
    tf=box.text_frame; tf.clear(); tf.word_wrap=True
    for i,item in enumerate(items):
        p=tf.paragraphs[0] if i==0 else tf.add_paragraph()
        p.text="• "+item; p.font.name="Microsoft JhengHei"; p.font.size=Pt(size); p.font.color.rgb=WHITE
        p.space_after=Pt(10)

def codebox(slide,code,x=.75,y=1.55,w=7.8,h=4.95,size=12):
    sh=slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE,Inches(x),Inches(y),Inches(w),Inches(h))
    sh.fill.solid(); sh.fill.fore_color.rgb=RGBColor(2,6,23); sh.line.color.rgb=RGBColor(71,85,105)
    text(slide,code,x+.25,y+.22,w-.5,h-.38,size,RGBColor(226,232,240),font="Consolas")

def footer(slide,page):
    text(slide,f"{page} / 20",12.15,7.12,.55,.22,9,MUTED,align=PP_ALIGN.RIGHT)

def notes(slide,s):
    slide.notes_slide.notes_text_frame.text=s

def new_slide():
    s=prs.slides.add_slide(prs.slide_layouts[6]); bg(s); return s

# 1
s=new_slide()
text(s,"SatNOGS",.82,1.05,11,.45,17,CYAN,True)
text(s,"多重索引觀測資料庫",.82,1.65,11,1,38,WHITE,True)
text(s,"問題 × 整體架構 × 每個功能實作 × 實際程式 × Demo",.82,2.85,11,.45,20,LIGHT)
for i,(t,c) in enumerate([("問題",CYAN),("架構",BLUE),("實作",TEAL),("Demo",ORANGE)]):
    sh=s.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE,Inches(.82+i*2.05),Inches(4.25),Inches(1.55),Inches(.52))
    sh.fill.solid(); sh.fill.fore_color.rgb=c; sh.line.fill.background()
    text(s,t,.82+i*2.05,4.32,1.55,.28,14,WHITE,True,PP_ALIGN.CENTER)
notes(s,"今天沿著問題、架構、功能實作、實際程式與Demo講，不只列資料結構。")

# 2
s=new_slide(); title(s,"專案要解決的問題","Problem")
card(s,.75,1.55,3.65,2.15,"精確查找","某ID、某衛星有哪些紀錄",CYAN)
card(s,4.84,1.55,3.65,2.15,"範圍查找","時間區間、頻率區間",BLUE)
card(s,8.93,1.55,3.65,2.15,"組合與排名","AND/OR/NOT、訊號Top-K",TEAL)
text(s,"只靠陣列逐筆掃描：不同查詢都可能重複檢查大量紀錄",.9,4.35,11.5,.55,18,ORANGE,True,PP_ALIGN.CENTER)
text(s,"多重索引把精確、範圍、集合與排名分工",.9,5.25,11.5,.55,17,LIGHT,True,PP_ALIGN.CENTER)
footer(s,2); notes(s,"專案要解決的是觀測資料的多型查詢。不是只提供陣列與掃描，而是依查詢需求建立多重索引。")

# 3
s=new_slide(); title(s,"資料入口與專案範圍","Scope")
bullets(s,["手邊 HDF5：read_h5.py解析metadata與waterfall","目錄批次：可輸出TSV","API擷取器：觀測清單、可取得的HDF5 artifact","C引擎：匯入、索引、查詢、Top-K、benchmark、REPL","SQLite是選配匯出／比較，不是C預設後端"],.75,1.55,5.8,4.9,16)
card(s,6.85,1.55,5.65,1.15,"外部格式","HDF5 / API",CYAN)
card(s,6.85,3.05,5.65,1.15,"交換介面","TSV、可選 JSON / SQLite",BLUE)
card(s,6.85,4.55,5.65,1.15,"C引擎","SatnogsDB + 多重索引",TEAL)
footer(s,3); notes(s,"Python處理外部格式，C處理資料結構與查詢。TSV是主要交換介面。不要把SQLite或Redis描述成C引擎預設完整後端。")

# 4
s=new_slide(); title(s,"整體架構","Architecture")
for i,(h,b,c) in enumerate([
("Python周邊","read_h5.py / fetch_satnogs.py",CYAN),
("adapters","TSV／HDF5匯入、benchmark",BLUE),
("engine","DB索引管理、查詢解析／執行",TEAL),
("ds","Hash、AVL、Stack、Heap、Queue",ORANGE),
("main.c","參數、REPL、輸出",GREEN)]):
    card(s,.68+i*2.48,1.7,2.18,3.1,h,b,c)
text(s,"分層：CLI不直接操作節點；資料結構不依賴終端介面",.85,5.45,11.6,.5,17,LIGHT,True,PP_ALIGN.CENTER)
footer(s,4); notes(s,"各層分工：Python轉資料，adapters接進C，engine統一索引與查詢，資料結構只提供能力，main負責介面。")

# 5
s=new_slide(); title(s,"核心資料與所有權","Data Model")
codebox(s,"""typedef struct Observation {
    long observation_id;
    char satellite_name[100];
    double start_time, end_time;
    double frequency;
    double signal_strength, signal_mean;
    double latitude, longitude, altitude;
    char start_time_iso[40];
    char file_path[512];
} Observation;""",.75,1.55,7.8,3.15,12)
card(s,8.85,1.55,3.65,2.05,"SatnogsDB","records擁有紀錄；sat/id/time/freq索引保存指標",CYAN)
card(s,8.85,3.95,3.65,2.05,"釋放責任","索引釋放節點；DB釋放Observation與陣列",ORANGE)
footer(s,5); notes(s,"Observation是canonical record。DB擁有紀錄陣列；各索引保存指標。講清楚生命週期與釋放責任。")

#6
s=new_slide(); title(s,"Demo：環境與執行入口","Demo")
codebox(s,"""docker build -t c-env .
docker run --rm -it -v "${PWD}/src:/app" c-env

cd src
make
./main --import ../95788349-52e7-4b54-9c05-60d8722b9ca1.h5 \
        --no-repl""",.75,1.55,8.15,4.15,13)
card(s,9.2,1.55,3.3,1.45,"進入入口","main()建立DB、CLI Queue、解析參數",CYAN)
card(s,9.2,3.35,3.3,1.45,"REPL","無--no-repl則進入satnogs>",BLUE)
card(s,9.2,5.15,3.3,1.15,"依賴","Python、h5py、numpy、read_h5.py",ORANGE)
footer(s,6); notes(s,"Demo先說明入口與依賴，再執行實際匯入。HDF5匯入需要Python橋接能找到。")

#7
s=new_slide(); title(s,"功能一：匯入與資料轉換","Import")
codebox(s,"""# read_h5.py
raw_meta = _decode_attr(f.attrs["metadata"])
metadata = json.loads(raw_meta)
wf = f["waterfall"]
start_time = _parse_iso_timestamp(
    _decode_attr(wf.attrs["start_time"]))
signal_max, signal_mean = _compute_signal_stats(wf)

# importer.c
snprintf(cmd, ..., "python ... read_h5.py ... --out tmp.tsv");
system(cmd);
import_tsv_file(db, tmp_tsv);""",.75,1.55,8.25,4.45,11)
card(s,9.25,1.55,3.25,1.45,"Python責任","metadata、TLE、waterfall、訊號",CYAN)
card(s,9.25,3.35,3.25,1.45,"交換介面","固定欄位TSV暫存檔",BLUE)
card(s,9.25,5.15,3.25,1.15,"C責任","逐列組Observation、db_insert",TEAL)
footer(s,7); notes(s,"講解HDF5→Python解析→暫存TSV→C importer→DB。這不是原生C HDF5完整整合。")

#8
s=new_slide(); title(s,"功能二：精確查找雜湊","Hash")
codebox(s,"""static uint64_t hash_string(const char *str) {
    uint64_t h = 14695981039346656037ULL;
    for (...) {
        h ^= (uint64_t)(*p);
        h *= 1099511628211ULL;
    }
    return h;
}

if ((key_count + 1.0) / size > 0.75)
    name_ht_rehash(ht, size * 2 + 1);
/* bucket衝突以 HashNode->next chaining */""",.75,1.55,7.85,4.35,11)
card(s,8.85,1.55,3.65,1.25,"名稱表","衛星名稱→多筆觀測",CYAN)
card(s,8.85,3.15,3.65,1.25,"ID表","觀測ID→單筆觀測",BLUE)
card(s,8.85,4.75,3.65,1.25,"查找成本","平均近O(1)，最壞受chain影響",TEAL)
footer(s,8); notes(s,"名稱雜湊FNV-1a、負載率重雜湊、Separate Chaining。ID雜湊概念相同且使用整數雜湊。")

#9
s=new_slide(); title(s,"功能三：範圍查找 AVL","AVL")
codebox(s,"""#define AVL_KEY_EPS 1e-6

if (fabs(key - node->key) <= AVL_KEY_EPS) {
    append_record_to_node(node, obs);
    tree->total_records++;
    return node;
}

update_height(node);
int bf = balance_factor(node);
/* 依bf與插入方向執行LL、RR、LR、RL旋轉 */""",.75,1.55,7.8,4.05,12)
card(s,8.85,1.55,3.65,1.25,"時間AVL","start_time→records",CYAN)
card(s,8.85,3.15,3.65,1.25,"頻率AVL","frequency→records",BLUE)
card(s,8.85,4.75,3.65,1.25,"範圍走訪","依上下界決定子樹與輸出命中",TEAL)
footer(s,9); notes(s,"相近key掛在節點linked list，不增加樹高。插入後更新高度和平衡因子並旋轉；範圍查詢剪枝可能子樹。")

#10
s=new_slide(); title(s,"功能四：批次匯入佇列","FIFO Queue")
codebox(s,"""/* CLI重複--import */
Queue *cli_imports = queue_create();
queue_enqueue(cli_imports, argv[++i]);

/* REPL batch */
char *tok = strtok(buf, " \t");
while (tok) {
    queue_enqueue(q, tok);
    tok = strtok(NULL, " \t");
}
import_batch_queue(db, q);""",.75,1.55,7.9,4.15,12)
card(s,8.9,1.55,3.6,1.25,"Queue責任","保存待匯入路徑順序",CYAN)
card(s,8.9,3.15,3.6,1.25,"分流","TSV、HDF5、目錄",BLUE)
card(s,8.9,4.75,3.6,1.25,"為何FIFO","批次依輸入順序處理",TEAL)
footer(s,10); notes(s,"Queue不是查詢核心，而是管理匯入工作。CLI與REPL先enqueue，再由import_batch_queue依副檔名分流。")

#11
s=new_slide(); title(s,"功能五：布林查詢前端","Parser")
codebox(s,"""static int op_precedence(TokenType t) {
    switch (t) {
        case TOK_NOT: return 3;
        case TOK_AND: return 2;
        case TOK_OR:  return 1;
        default:      return 0;
    }
}

/* Shunting-yard：
predicate -> postfix
左括號 -> Stack
右括號 -> pop至左括號
運算子 -> 比較優先序後push/pop */""",.75,1.55,8.05,4.35,12)
card(s,9.05,1.55,3.45,1.25,"中序","sat=... AND (...) ",CYAN)
card(s,9.05,3.15,3.45,1.25,"後序","... OR AND",BLUE)
card(s,9.05,4.75,3.45,1.25,"優先序","NOT > AND > OR",TEAL)
footer(s,11); notes(s,"先tokenize，再用Shunting-yard轉後序。可用postfix先驗證運算式，再進query執行。")

#12
s=new_slide(); title(s,"功能六：後序查詢執行","Execution")
codebox(s,"""if (sat) return db_find_by_sat(...); // Hash
if (id)  return db_find_by_id(...);   // Hash
if (time) return db_range_time(...);  // AVL
if (freq) return db_range_freq(...);  // AVL
if (sig)  /* 目前掃描db->records */

/* postfix求值 */
AND -> obs_set_intersect(left, right);
OR  -> obs_set_union(left, right);
NOT -> universe - operand;""",.75,1.55,8.15,4.25,12)
card(s,9.15,1.55,3.35,1.25,"集合運算","依ID合併、去重",CYAN)
card(s,9.15,3.15,3.35,1.25,"訊號條件","目前無索引，全表掃描",ORANGE)
card(s,9.15,4.75,3.35,1.25,"限制","無成本估算／短路",BLUE)
footer(s,12); notes(s,"predicate產生集合；後序遇AND/OR/NOT進行Stack與集合運算。sig目前掃描全表。")

#13
s=new_slide(); title(s,"功能七：訊號 Top-K","Min Heap")
codebox(s,"""if (heap->size < heap->capacity) {
    heap->data[heap->size] = obs;
    sift_up(heap, heap->size);
    heap->size++;
} else if (obs->signal_strength >
           heap->data[0]->signal_strength) {
    heap->data[0] = obs;
    sift_down(heap, 0);
}

/* pop後反轉 → 強到弱 */""",.75,1.55,7.9,4.15,12)
card(s,8.9,1.55,3.6,1.25,"堆頂","目前入選者最弱者",CYAN)
card(s,8.9,3.15,3.6,1.25,"複雜度","O(N log K)、額外O(K)",BLUE)
card(s,8.9,4.75,3.6,1.25,"候選來源","全體或query結果集合",TEAL)
footer(s,13); notes(s,"容量K的Min Heap只維持前K；只有比堆頂強才替換。Heap不是完整排序。")

#14
s=new_slide(); title(s,"功能八：統計與 benchmark","Benchmark")
bullets(s,["stats：Hash bucket/chain、AVL node/record/height","sat/ID：Hash對線性掃描","time/freq：AVL對線性掃描","Top-K：Min Heap對完整qsort","固定seed synthetic N可重現測試"],.75,1.55,6.1,4.85,17)
codebox(s,"double t0 = bench_now_us();\nres = db_find_by_sat(db, sat);\ndouble t1 = bench_now_us();\nprintf(\"%.2f us\", t1-t0);",7.15,2.05,5.35,2.15,14)
text(s,"比較要看命中數、資料量與工作量，不把單次微秒當跨機保證",7.15,4.65,5.35,.9,15,ORANGE,True)
footer(s,14); notes(s,"benchmark比較相同查詢的索引與掃描。要同時看命中數和環境，不只報絕對時間。")

#15
s=new_slide(); title(s,"Demo：一條完整查詢的程式路徑","Demo")
codebox(s,"""satnogs> postfix sat=PEARL-1B AND freq>=400M
satnogs> query sat=PEARL-1B AND freq>=400M

REPL
 -> query_execute()
 -> tokenize_query() -> shunting_yard()
 -> eval_predicate()
 -> db_find_by_sat() / db_range_freq()
 -> obs_set_intersect()
 -> obs_set_print()""",.75,1.55,8.15,4.55,12)
card(s,9.15,1.55,3.35,1.25,"講法1","先用postfix驗證轉換",CYAN)
card(s,9.15,3.15,3.35,1.25,"講法2","衛星走Hash、頻率走AVL",BLUE)
card(s,9.15,4.75,3.35,1.25,"講法3","AND再交集並輸出",TEAL)
footer(s,15); notes(s,"Demo從終端一路追到函式呼叫。先驗證postfix，再解釋索引與集合運算。")

#16
s=new_slide(); title(s,"Demo：匯入、批次與 Top-K","Demo")
codebox(s,"""satnogs> import ../95788349-52e7-4b54-9c05-60d8722b9ca1.h5
satnogs> stats
satnogs> topk 5
satnogs> topk 5 sat=PEARL-1B

匯入：import_h5_path -> Python -> TSV -> db_insert
排名：records/ query -> db_top_k_signal -> MinHeap""",.75,1.55,8.2,4.45,12)
card(s,9.2,1.55,3.3,1.35,"匯入驗證","stats看紀錄與索引",CYAN)
card(s,9.2,3.25,3.3,1.35,"全體Top-K","db_all_records→heap",BLUE)
card(s,9.2,4.95,3.3,1.35,"條件Top-K","query→候選集合→heap",TEAL)
footer(s,16); notes(s,"把終端畫面和函式逐層對應。匯入中間經Python與TSV；Top-K可全體或先查詢。")

#17
s=new_slide(); title(s,"測試與錯誤處理","Tests")
bullets(s,["Hash碰撞、重複ID、擴容","AVL平衡、重複key、範圍","Stack、布林查詢、NOT、錯誤語法","Min Heap Top-K","Queue與真實HDF5匯入整合"],.75,1.55,6.1,4.9,17)
card(s,7.15,1.55,5.35,1.25,"語法錯誤","回傳error message",CYAN)
card(s,7.15,3.15,5.35,1.25,"malformed TSV","跳過並印line",BLUE)
card(s,7.15,4.75,5.35,1.25,"整合失敗","缺Python/h5py時HDF5橋接失敗",ORANGE)
footer(s,17); notes(s,"測試直接呼叫資料結構與engine。講清楚目前處理的是哪些錯誤，以及哪些復原仍需加強。")

#18
s=new_slide(); title(s,"設計取捨與目前限制","Limits")
bullets(s,["記憶體內原型：無持久化、交易、並行控制","查詢先為每個predicate建立完整集合；無成本估算／短路","sig條件掃描全表；沒有訊號索引","HDF5是Python→TSV→C，不是原生C完整整合","固定字串／容量／壓力測試可再加強"],.75,1.55,7.25,4.9,17)
card(s,8.35,1.55,4.15,1.35,"定位","資料結構整合原型",CYAN)
card(s,8.35,3.25,4.15,1.35,"下一步","訊號索引、復原、持久化",TEAL)
card(s,8.35,4.95,4.15,1.35,"不要誤說","SQLite／Redis／HDF5已完整啟用",ORANGE)
footer(s,18); notes(s,"避免把原型講成完整生產資料庫。指出真正限制與未來方向。")

#19
s=new_slide(); title(s,"分工與實作總結","Summary")
rows=[
("精確查找","Hash Table","名稱／ID"),
("範圍查找","AVL","時間／頻率"),
("複合查詢","Stack＋集合","AND/OR/NOT"),
("訊號Top-K","Min Heap","候選前K"),
("批次匯入","Queue","FIFO路徑"),
("外部格式","Python","HDF5/API→TSV")]
text(s,"需求",.9,1.55,2.2,.35,15,CYAN,True)
text(s,"資料結構／程式",3.15,1.55,3.2,.35,15,CYAN,True)
text(s,"用途",7.05,1.55,3.2,.35,15,CYAN,True)
for i,(a,b,c) in enumerate(rows):
    y=2.08+i*.72
    text(s,a,.9,y,2.2,.38,14,WHITE)
    text(s,b,3.15,y,3.2,.38,14,LIGHT)
    text(s,c,7.05,y,4.3,.38,14,LIGHT)
footer(s,19); notes(s,"每種資料結構都有對應查詢需求，不是為展示而加入。")

#20
s=new_slide(); title(s,"總結與提問","Conclusion")
text(s,"資料進來 → 建立索引 → 查詢 → 排名",.85,1.65,11.6,.7,30,WHITE,True,PP_ALIGN.CENTER)
card(s,.75,3.05,2.72,1.55,"Hash","精確查找",CYAN)
card(s,3.78,3.05,2.72,1.55,"AVL","範圍查找",BLUE)
card(s,6.81,3.05,2.72,1.55,"Stack / Heap","布林與Top-K",TEAL)
card(s,9.84,3.05,2.72,1.55,"Queue","批次匯入",ORANGE)
text(s,"問題與討論",.85,5.45,11.6,.55,26,CYAN,True,PP_ALIGN.CENTER)
footer(s,20); notes(s,"回到核心問題：多型查詢如何分工。Demo建議觀眾看到HDF5一路變成索引、查詢與結果。")

# 21–34：程式深挖頁。每頁擷取可逐段講解的實際程式。
def detail_code_page(page, heading, kicker, code, side_heading, side_body, accent=CYAN):
    s = new_slide()
    title(s, heading, kicker)
    codebox(s, code, .65, 1.55, 8.15, 5.15, 10)
    card(s, 9.05, 1.55, 3.55, 3.8, side_heading, side_body, accent)
    footer(s, page)
    return s

s = detail_code_page(21, "Hash演算法：字串用FNV-1a，ID用SplitMix風格", "Code Deep Dive",
"""/* 字串：FNV-1a 64-bit */
uint64_t hash_string(const char *str) {
 h=14695981039346656037ULL;
 for (unsigned char *p=(void*)str; *p; ++p) {
   h ^= (uint64_t)(*p);
   h *= 1099511628211ULL;
 }
 return h;
}

/* 整數：SplitMix-style mixing */
uint64_t hash_long(long key) {
 uint64_t x=(uint64_t)key;
 x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
 x=(x^(x>>27))*0x94d049bb133111ebULL;
 return x^(x>>31);
}

idx = hash % bucket_count;""",
"演算法分工","字串逐字元XOR再乘；整數先位元混合再打散。雜湊只降低碰撞機率，仍要處理碰撞。",CYAN)

s = detail_code_page(22, "NameHash：負載率、chain與新增衛星", "Code Deep Dive",
"""if ((double)(key_count+1)/size > 0.75)
    name_ht_rehash(ht, size*2+1);

idx = hash_string(name) % ht->size;
cur = ht->buckets[idx];
while (cur) {
    if (strcmp(cur->satellite_name,name)==0) {
        cur->observations[cur->count++] = obs;
        return 0;
    }
    cur = cur->next;
}
/* 找不到同名節點才建立新HashNode，
   observations陣列初始容量為8 */""",
"Separate Chaining","同bucket的不同衛星由next串起；同衛星則放進節點的observations陣列。",BLUE)

s = detail_code_page(23, "ID去重：db_insert先查，再複製並建索引", "Code Deep Dive",
"""int db_insert(SatnogsDB *db,
              const Observation *obs) {
  if (id_ht_search(db->id_index,
                   obs->observation_id) != NULL)
      return 1;  /* 重複，略過 */

  Observation *copy=malloc(sizeof(*copy));
  memcpy(copy, obs, sizeof(*copy));
  db->records[db->count++] = copy;

  name_ht_insert(...);
  id_ht_insert(...);
  avl_insert(time_index,...);
  avl_insert(freq_index,...);
  return 0;
}""",
"為何先查","批次重複匯入時避免建立重複紀錄與四種索引。若中途索引失敗，目前不是完整transaction/rollback。",ORANGE)

s = detail_code_page(24, "AVL插入：重複key、高度、平衡與旋轉判斷", "Code Deep Dive",
"""#define AVL_KEY_EPS 1e-6

if (fabs(key-node->key)<=AVL_KEY_EPS) {
    append_record_to_node(node,obs);
    tree->total_records++;
    return node;
}
/* 遞迴插入左/右後 */
update_height(node);
bf = balance_factor(node);

if (bf>1 && key<node->left->key)
    return rotate_right(node);       /* LL */
if (bf<-1 && key>node->right->key)
    return rotate_left(node);        /* RR */
/* bf>1且key在左子右邊：LR
   bf<-1且key在右子左邊：RL */""",
"四種旋轉","LL右旋、RR左旋、LR先左旋子樹再右旋、RL先右旋子樹再左旋。相同key掛linked list。",TEAL)

s = detail_code_page(25, "AVL範圍查詢：上下界、linked list與剪枝", "Code Deep Dive",
"""if (node->key > min_key-AVL_KEY_EPS)
    range_traverse(node->left,...);

ge_min = inclusive
 ? node->key >= min_key-AVL_KEY_EPS
 : node->key >  min_key+AVL_KEY_EPS;
le_max = inclusive
 ? node->key <= max_key+AVL_KEY_EPS
 : node->key <  max_key-AVL_KEY_EPS;

if (ge_min && le_max)
    for (ln=node->records; ln; ln=ln->next)
        obs_set_add(out,ln->obs);

if (node->key < max_key+AVL_KEY_EPS)
    range_traverse(node->right,...);""",
"複雜度觀念","依上下界決定是否走左右子樹；命中節點再輸出其所有重複key紀錄。理想約O(logN+M)，M為輸出筆數。",CYAN)

s = detail_code_page(26, "查詢前端：Shunting-yard與Stack逐步轉後序", "Code Deep Dive",
"""if (tok->type == TOK_PRED)
    postfix[out_n++] = *tok;
else if (tok->type == TOK_LPAREN)
    stack_push(op_stack,tok);
else if (tok->type == TOK_RPAREN)
    /* pop運算子直到左括號 */
else if (is_operator(tok->type)) {
    /* 比較優先序；
       NOT右結合、AND/OR左結合 */
    stack_push(op_stack,tok);
}

例：
sat=A AND (freq>=400M OR time<2026-11-01)
大致後序：
sat=A freq>=400M time<... OR AND""",
"先轉後序","括號內的OR先組成運算，再和sat做AND。先用postfix確認優先序，再執行query。",BLUE)

s = detail_code_page(27, "Predicate分派：欄位對索引", "Code Deep Dive",
"""split_predicate(pred,&field,&op,&val);

if sat/satellite -> db_find_by_sat(...); // Hash
if id            -> db_find_by_id(...);   // Hash
if time          -> db_range_time(...);   // AVL
if freq          -> db_range_freq(...);   // AVL
if sig {
    for (i=0;i<db->count;i++)             // 掃描
       if (符合訊號閾值) add;
}

欄位、運算子或數值錯誤
-> QueryPlanInfo.error_msg""",
"分派中心","freq還處理k/M/G；time處理ISO或numeric timestamp。這版sig沒有索引，確實全表掃描。",ORANGE)

s = detail_code_page(28, "ResultSet與集合運算：排序、合併、去重", "Code Deep Dive",
"""ObsResultSet *obs_set_intersect(a,b);
ObsResultSet *obs_set_union(a,b);
ObsResultSet *obs_set_difference(universe,exclude);

AND -> intersect
OR  -> union
NOT -> universe minus operand

集合通常依 observation_id排序/比對，
重複指標最後deduplicate。""",
"為何去重","同一筆Observation可能由重複key、索引或linked list出現多次。結果是指標陣列，不重複複製Observation本體。",TEAL)

s = detail_code_page(29, "MinHeap：sift_up、sift_down與Top-K取出", "Code Deep Dive",
"""if (heap->size < heap->capacity) {
    data[size]=obs;
    sift_up(heap,size);
    size++;
} else if (obs->signal_strength >
           data[0]->signal_strength) {
    data[0]=obs;
    sift_down(heap,0);
}

取出：
add root;
root = last element;
size--;
sift_down(heap,0);
/* pop結果為弱到強，最後反轉成強到弱 */""",
"堆頂的意思","堆頂是目前入選K筆中最弱者。只有新資料比它強才取代。不是完整排序，是容量K維護。",CYAN)

s = detail_code_page(30, "Queue：鏈結串列的enqueue、dequeue與批次分流", "Code Deep Dive",
"""enqueue:
node=malloc; node->path=dup(path);
if (tail) tail->next=node;
else head=node;
tail=node; size++;

dequeue:
node=head;
path=node->path;
head=node->next;
if (!head) tail=NULL;
free(node); size--;
return path;""",
"FIFO用途","先進來先匯入。TSV直接讀；.h5或目錄走read_h5；回傳path由呼叫者free。",BLUE)

s = detail_code_page(31, "TSV匯入與HDF5橋接：固定欄位到db_insert", "Code Deep Dive",
"""split_tsv_line(line,cols,16);
Observation obs;
memset(&obs,0,sizeof(obs));
obs.observation_id=strtol(cols[0],NULL,10);
snprintf(obs.satellite_name,...,cols[1]);
obs.start_time=strtod(cols[2],NULL);
obs.frequency=strtod(cols[4],NULL);
obs.signal_strength=strtod(cols[5],NULL);
db_insert(db,&obs);

HDF5:
python read_h5.py file_or_dir --out tmp.tsv
system(cmd);
import_tsv_file(db,tmp.tsv);""",
"轉換責任","不足12欄或錯誤列可跳過並印行號。C建立stack Observation後db_insert再複製進DB。",ORANGE)

s = detail_code_page(32, "read_h5.py：metadata、TLE、waterfall與訊號校正", "Code Deep Dive",
"""metadata=json.loads(_decode_attr(f.attrs["metadata"]))
tle=metadata.get("tle","")
satellite=_extract_satellite_name(tle)

wf=f["waterfall"]
start=_parse_iso_timestamp(
    _decode_attr(wf.attrs["start_time"]))
duration=np.max(wf["relative_time"][:])
end=start+duration

calibrated=data*np.asarray(scale)
             +np.asarray(offset)
signal_max=np.max(calibrated)
signal_mean=np.mean(calibrated)""",
"Python責任","從metadata/TLE取觀測資訊；從waterfall取時間與訊號矩陣；校正後輸出固定TSV欄位。",TEAL)

s = detail_code_page(33, "main入口：參數Queue、匯入、查詢與REPL分流", "Code Deep Dive",
"""db=db_create(1021);
cli_imports=queue_create();
/* 參數：
--import -> queue_enqueue
--query  -> cli_query
--topk   -> cli_topk
--no-repl*/

import_batch_queue(db,cli_imports);
if (cli_query)
    run_query_and_print(db,cli_query,cli_topk);

if (no_repl) { db_destroy(db); return 0; }

REPL依字串前綴分流到
stats/import/batch/sat/id/postfix/query/topk。""",
"入口角色","main負責參數、呼叫順序與介面；不直接操作AVL節點。實際索引與查詢由DB/engine負責。",CYAN)

s = detail_code_page(34, "完整Demo走讀：HDF5到索引，再到查詢與Top-K", "Code Deep Dive",
"""import <h5>
 -> import_h5_path
 -> read_h5.py
 -> temporary TSV
 -> import_tsv_file
 -> db_insert
 -> Hash / AVL索引

postfix <expr>
query <expr>
 -> tokenize -> Shunting-yard
 -> predicate -> Hash/AVL
 -> AND/OR/NOT集合運算

topk <K> [expr]
 -> 候選records
 -> db_top_k_signal
 -> MinHeap -> 強到弱""",
"Demo講法","先用stats驗證匯入，再用postfix驗證運算式，最後用query/topk追完整呼叫。",ORANGE)

# 投影片備註也使用較口語、淺白的講法。
oral_notes = [
    "大家好，今天報告不是只列我們用了哪些資料結構，而是要把專案串起來講：問題、架構、功能怎麼實作、實際程式長什麼樣，以及最後怎麼Demo。",
    "先想一個情境：資料庫裡有很多衛星觀測，有人可能查某個ID、某顆衛星、某段時間或頻率，或是符合條件裡哪幾筆訊號最強。如果只有陣列，查很可能要掃很多筆，所以我們依查詢需求建立多重索引。",
    "資料可能來自手邊的HDF5或API。Python負責讀外部格式並整理成固定欄位，現在主要交給C的是TSV。C再匯入、建立索引、查詢和排名。專案有SQLite匯出，但不要把目前C引擎說成已完整用SQLite。",
    "整體分層可以這樣看：Python負責外部資料，C adapter負責匯入和測試，engine負責DB與查詢，資料結構層負責Hash、AVL、Stack、Heap、Queue。這樣終端介面不用直接操作節點，各層職責比較清楚。",
    "先看一筆資料的模型。Observation包含觀測ID、衛星、時間、頻率、訊號和位置。SatnogsDB保存真正的紀錄；雜湊和AVL裡的節點保存指標，不複製整筆資料。講所有權時要說清楚：DB統一釋放紀錄，索引只釋放自己的節點。",
    "實際執示先建或啟動Docker，進到src執行make，再跑main。加--no-repl會執行完指定參數就結束；沒加就進REPL。HDF5 Demo需要找到read_h5.py，也要有Python、h5py和numpy。",
    "匯入可以一句話講成：Python讀HDF5，整理成TSV，C逐列建立Observation，再呼叫db_insert。Python負責metadata、TLE、waterfall和訊號校正；C負責索引與查詢。這目前是Python→暫存TSV→C的橋接，不是原生C完整HDF5整合。",
    "雜湊適合精確查找。衛星名稱丟進FNV-1a，算出bucket；負載太高就擴容重雜湊。碰撞用鏈結串列。名稱表一個節點代表一個衛星及多筆觀測，ID表概念類似但每個ID通常對應一筆。平均接近O(1)，碰撞集中時最壞會受chain影響。",
    "雜湊不能自然處理頻率區間，所以時間和頻率各有AVL。插入後更新高度並檢查失衡，做LL、RR、LR或RL旋轉。相同或非常接近的key掛在節點linked list，不增加樹高。範圍查詢再依上下界決定走哪些子樹。",
    "這頁講批次匯入。一次匯入多個檔案時先放進FIFO Queue，先進來先處理。--import或REPL batch都先enqueue，再由import_batch_queue取出；TSV直接匯入，HDF5或目錄交給Python橋接。",
    "複合查詢不是照文字直接執行。程式先切成條件、AND、OR、NOT和括號，再用Shunting-yard加Stack轉後序。NOT優先最高，AND其次，OR最低。建議先用postfix確認轉換，再用query執行。",
    "後序執行時，每個條件先得到結果集合；AND取交集，OR取聯集，NOT用全部資料減掉operand。sat/id走Hash，time/freq走AVL。sig目前沒有訊號索引，會掃描全部紀錄。這個引擷取每個predicate建立集合，目前沒有成本估算或短路。",
    "假設要找前5筆訊號。不一定要完整排序。容量為5的最小堆，堆頂是目前入選者最弱的一筆；新資料比堆頂強才取代並調整。最後取出再反轉，得到強到弱。時間約O(N log K)，額外空間O(K)。帶條件時先查出候選再進heap。",
    "stats可以看Hash、AVL的結構狀態。benchmark會比較Hash或AVL與線性掃描，也比較Heap與完整排序。報告數字要看資料量、命中數和是否回答同一問題，不要把一次微秒結果說成所有機器都一樣。",
    "可以Demo一條完整查詢。先用postfix確認運算式，再用query。程式會tokenize、轉後序、執行predicate；衛星走NameHash，頻率走FreqAVL，最後AND取交集並印出。若有sig，要提醒它目前掃描全表。",
    "Demo匯入時沿著程式講，不要只說成功。HDF5→Python→暫存TSV→C importer→db_insert→更新索引。匯入後用stats驗證。topk 5是全體排名；topk加條件則先查候選再進heap。",
    "測試直接呼叫資料結構和engine。例如Hash碰撞、AVL重複key、布林查詢、NOT、heap前K。live demo可先跑make test再展示案例。語法錯誤會回傳訊息，malformed TSV可能跳過並印行號，缺Python或h5py時HDF5橋接可能失敗；完整交易復原仍需加強。",
    "這頁要避免把原型講成正式產品。目前資料主要在記憶體，沒有持久化、交易、並行控制；查詢沒有成本估算；sig全掃描；HDF5是Python橋接。看到SQLite、HDF5或Redis選項也要看實際環境。未來可以先做訊號索引、復原、持久化。",
    "收束成：Hash處理精確、AVL處理範圍、Heap處理Top-K、Stack處理查詢運算、Queue處理批次匯入。Python處理外部格式，C負責索引與查詢引擎。每種資料結構都有對應需求，不是為了湊數。",
    "回到一開始：同一份觀測資料會有很多查詢需求。我們用Hash、AVL、Heap、Stack、Queue分工。Demo希望大家看到一筆HDF5一路變成Observation、進入索引，再透過查詢回傳結果。謝謝大家，歡迎提問。"
]
for i, s in enumerate(prs.slides):
    if i < len(oral_notes):
        s.notes_slide.notes_text_frame.text = oral_notes[i]

detail_notes = [
"這頁先分開看字串與整數雜湊。字串用FNV-1a逐字元XOR再乘；ID用SplitMix風格位元混合。重點是雜湊不是加密，也不能保證沒有碰撞，最後還要對bucket取餘數並處理碰撞。",
"名稱雜湊先看負載率，超過0.75就擴容重雜湊。算出bucket後沿鏈找同名衛星；找到就把觀測指標放進節點陣列，找不到才建立節點。這裡同bucket若是不同衛星，用next chaining。",
"db_insert先查ID雜湊，所以重複observation ID會回傳並略過。確認不是重複後才複製Observation到DB，再更新四種索引。要補充目前沒有完整transaction：中途索引失敗可能沒有完整rollback。",
"AVL重複key在epsilon內就掛到節點linked list，不新增樹節點。插入後更新高度、計算平衡因子，再依LL、RR、LR、RL判斷旋轉。可用圖示比手勢帶過四種旋轉。",
"範圍查詢先依上下界決定是否進左右子樹，再判斷目前節點是否落在範圍。命中節點要把records linked list全部加入；相近double用epsilon處理。理想成本是O(logN+M)。",
"查詢字串先由tokenizer切token，再由Shunting-yard配Stack轉後序。predicate直接輸出，括號進出，運算子依優先序。NOT最高、AND其次、OR最低；NOT右結合，AND/OR左結合。",
"這是predicate分派中心。先切field、operator、value，再依欄位選Hash、AVL或掃描。sat和id精確查找；time/freq範圍；sig目前掃描；錯誤欄位或數值會回傳error message。",
"查詢結果是Observation指標的結果集合。AND、OR、NOT對應交集、聯集、差集。集合運算依observation ID合併或比對，最後deduplicate，避免重複索引結果重複出現。",
"容量K未滿就加入並sift_up；滿了只有新訊號比heap root強才取代並sift_down。取出root後補最後一筆並向下調整。pop是弱到強，反轉後成強到弱。",
"Queue是鏈結串列。enqueue接到tail；dequeue取head並移動head，空了清tail。import_batch_queue再依副檔名分流。這裡講的是匯入工作順序，不是查詢索引。",
"TSV先split成欄位，不足12欄可能跳過；數字用strtol/strtod轉換，文字用snprintf複製，再組成Observation。HDF5則呼叫Python產生暫存TSV，再走相同import_tsv_file。",
"read_h5.py先讀metadata和TLE，再讀waterfall開始時間、relative_time與訊號矩陣。開始時間轉Unix epoch，end_time等於開始加duration；若有scale、offset就校正訊號後取最大與平均。",
"main先建立DB與CLI Queue，再解析參數。重複--import進Queue，query/topk保存參數，no-repl控制是否進REPL。進REPL後依字串前綴分流到各命令；索引細節不由main直接操作。",
"完整Demo要按呼叫路徑講：匯入先走Python和TSV，再db_insert建立Hash/AVL。查詢走tokenize、Shunting-yard、predicate、集合運算。Top-K先取得全體或查詢候選，再進最小堆並反轉。"
]
for j, note in enumerate(detail_notes, start=20):
    if j < len(prs.slides):
        prs.slides[j].notes_slide.notes_text_frame.text = note

prs.save(OUT)
print(OUT)
