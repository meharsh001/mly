#include <locale.h>
#include <ctype.h>
#include <sched.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ncurses.h>
#include <stdbool.h>
#include <sys/types.h>

#define PROGRAM_NAME ".mly"

// prevents gcc warnings-as-errors from being a problem.
#define PARAMETER_AWAITING_IMPL(param) (void)(param)

#define TAB_SPACES 4

// compile with the 'exec' command and extra posix stuff. Very stupid.
#define LET_ME_SHOOT_MY_OWN_FOOT 1

#if LET_ME_SHOOT_MY_OWN_FOOT
#include <spawn.h>
#endif

#define max(a,b) (((a)>(b))?(a):(b))
#define min(a,b) (((a)<(b))?(a):(b))

#define CTRL_S 0b00010011
#define CTRL_C 3
#define CTRL_V 22
#define CTRL_G 7
#define CTRL_F 6
#define CTRL_X 24
#define TERM_TAB 9
// CTRL-arrow navigation (words)
#define WORD_LEFT 42
#define WORD_RIGHT 57

//replace
#define CTRL_H 8
//ENTER/CTRL-J
#define ENTER_OR_CTRL_J 10

typedef enum LintMode{

    C,
    CXX,
    CS,
    RS,
    MD,
    ASSEMBLY_COMMON,
    ASSEMBLY_EM8196,
    PYTHON,
    LUA,
    JAVA,
    JS


}LintMode;

// technically would need 'dirty' checking, but vscode doesn't even bother with that tbh.
// could use mtime (unix only?) or inotify (linux only) anyways.
#define FILE_CHANGES_UNSAVED 0b1

typedef struct{

    int lintMode;
    char * savePath;
    char ** buffer;
    size_t lines;
    //FILE * fd;
    int fflags; // file flags
    size_t offsetY;
    size_t offsetX;

} mlyFile;

#define ver "0.0.3"

int should_quit = 0;

// always adds 3 to cx as offset. cy is +1
// hopefully never can accidentally go negative? (todo: verify)
size_t cx = 0,cy = 0;

char spinner(char state){
    switch (state) {
        case '/':
            return '\\';
        case '\\':
            return '/';
    }

    return 'x';
}

int deallocateFile(mlyFile * inst,bool doSelf){

    for(size_t i = 0; i < inst->lines; i++){
        free(inst->buffer[i]); // will work because we (questionably) malloc'ed everything.
    }

    free(inst->buffer);
    free(inst->savePath);

    if(doSelf){ // just so address sanitiser is clean.
        free(inst);
    }

    return 0;
}

//AWFUL, RUSHED IMPL
int saveFile(mlyFile * inst){


    //errm... error checking?
    FILE * write = fopen(inst->savePath, "w");

    // clear file crappily
    fprintf(write, "%s","");

    fclose(write);

    FILE * write2 = fopen(inst->savePath, "a");

    for(size_t i = 0; i < inst->lines; i++){
        // incompetent.
        fprintf(write2, "%s%s",inst->buffer[i],i+1 == inst->lines ? "" : "\n");
    }

    fclose(write2); // already frees fd

    if(inst->fflags & FILE_CHANGES_UNSAVED){
        inst->fflags ^= FILE_CHANGES_UNSAVED;
    }

    return 0;
}

char * rm_char(char * line,size_t pos){

    int s = 0;

    if(line == NULL) {return line;}

    size_t len = strlen(line);

    if(pos > len){
        return line;
    }

    char * newStr = malloc(sizeof(char) * (len + 1));
    newStr[len-1] = '\0';

    strncpy(newStr, line ,pos - 1);
    //newStr[pos - 1] = line[pos];
    
    strncpy(newStr + pos - 1, line + pos, len - pos ); // i love how c lets me offset like this!

    if(!s){
    free(line);
    }

    return newStr;
}

// returns where the 'fragment' begins OR cursor position if invalid state. Used so backspace behaves like other editors (goes to original end of prev line.)
int remove_newline(mlyFile * inst,size_t position_x,size_t position_y){


    if(position_x >0 || position_y == 0){
        return position_x;
    }
    size_t sl = strlen(inst->buffer[position_y - 1]);


    size_t len1 = sl;
    char * fragment = inst->buffer[position_y];
    size_t fraglen = strlen(fragment);

    char  * toReplace = malloc(sizeof(char) * (len1 + fraglen + 1));
    toReplace[len1 + fraglen] = '\0';

    strncpy(toReplace, inst->buffer[position_y-1], len1);
    // append deleted line's string
    strncpy(toReplace + len1, fragment,fraglen);
    free(inst->buffer[position_y]);
    free(inst->buffer[position_y-1]);
    inst->buffer[position_y - 1] = toReplace;


    inst->buffer[position_y] = "\0"; // so we can relocate if at the bottom.

    inst->lines--;
    
    char * prev = inst->buffer[inst->lines];

    size_t x;
    // should do nothing if already at edge.
    for(x = inst->lines; x >= position_y; x--){

        //swap downwards by changing what our pointers point to.
        // we don't have to free since nothing was created.
        char * p2 = inst->buffer[x];
        inst->buffer[x] = prev;
        prev = p2;

    }

    // inc and then try realloc
    char ** newBuffer = realloc(inst->buffer, sizeof(char*) * inst->lines);

    if(newBuffer){
        inst->buffer = newBuffer;
    }else{
        // umm... awkward
        exit(1);
    }
        
    return len1;
}

#define byte_get(val,pos) ((val >> (pos*8)) & 0xFF)



// this is a very slow impl. We need to use a different data structure (not a list either) at some point, like maybe a 'line' struct with a pos?
void insert_newline(mlyFile * inst,size_t position_x,size_t position_y){

    size_t sl = strlen(inst->buffer[position_y]);

    if(position_x > sl){
        position_x = sl; // since we don't wanna fill to whitespace there (i assume)
    }

    size_t len1 = sl - position_x;
    char * fragment = malloc(sizeof(char) * (len1 + 1));
    fragment[len1] = '\0';
    strncpy(fragment, inst->buffer[position_y] + position_x, len1);

    char  * newLine1 = malloc(sizeof(char) * (position_x + 1));
    newLine1[position_x] = '\0';

    strncpy(newLine1, inst->buffer[position_y],position_x);
    free(inst->buffer[position_y]);
    inst->buffer[position_y] = newLine1;

    inst->lines++;

    // inc and then try realloc
    char ** newBuffer = realloc(inst->buffer, sizeof(char*) * inst->lines);
    //newBuffer[inst->lines] = '\0';

    if(newBuffer){
        inst->buffer = newBuffer;
    }else{
        // umm... awkward
        exit(1);
    }

    char * prev = inst->buffer[position_y + 1];


    // should do nothing if already at edge.
    for(size_t i = position_y + 1; i < inst->lines - 1; i++){
        //swap downwards by changing what our pointers point to.
        // we don't have to free since nothing was created.
        char * p2 = inst->buffer[i + 1];
        inst->buffer[i + 1] = prev;
        prev = p2;
    }



    inst->buffer[position_y + 1] = fragment;


}


// turns out getline does NOT free itself.
//also, `ssize_t` must be enforced. IT DOESN'T CRASH **SPECIFICALLY WITH ASAN ON**, but release can and will!
ssize_t countLines(const char * path){
    FILE* file = fopen(path, "r");

    if(!file){
        printf("%s\n","ERROR reading file!");
        return -1;
    }

    char* line = NULL; size_t size;

    size_t ln = 0; ssize_t r;


    while((r = getline(&line, &size, file)) != -1){
        ln++;
    }

    free(line);

    fclose(file);

    return ln;
}

mlyFile * readFile(const char * path){

    // wasteful
    ssize_t sz = countLines(path);

    FILE* file = fopen(path, "r");

    if(!file || sz == -1){
        printf("%s\n","ERROR reading file!");
        return NULL;
    }

    char* line = NULL; size_t size;

    size_t ln = 0; ssize_t r;

    sz == 0 ? sz = 1 : sz;

    char ** lines = malloc(sz * sizeof(char *));

    while((r = getline(&line, &size, file)) != -1){


        lines[ln] = malloc((r+1) * sizeof(char));

        memcpy(lines[ln], line, r);
        lines[ln][r] = '\0';

        // visual-only fix
        if(lines[ln][r-1] == '\n'){
            lines[ln][r-1] = '\0';
        }

        ln++;
    }

    if(ln == 0){
        ln = 1;
        lines[0] = malloc(sizeof(char) * 57); 
        lines[0][56] = '\0';
        strncpy(lines[0],"mly does not like empty files :( (tmp overwrite buffer)",56);
    }

    free(line);

    fclose(file);

    size_t plen = strlen(path);
    mlyFile * inst = malloc(sizeof(mlyFile));
    inst->savePath = malloc(sizeof(char) * (plen + 1) ); inst->savePath[plen] = '\0';
    inst->lintMode = C; strncpy(inst->savePath,path,plen); inst->buffer = lines; inst->lines = ln; inst->offsetY = 0; inst->offsetX = 0;

    return inst;
}

typedef struct{
    unsigned long fileReference;
    bool reallocated;
    const char * message;
    int8_t lastCode;
}mly_result_t;

mmask_t mouse_ev = 0; mmask_t m_result;

int8_t cmdparse(char * command,char * env[],mlyFile * inst,mly_result_t * res){

    if(!command) return -1;

    PARAMETER_AWAITING_IMPL(env);

    res->fileReference = 0;
    res->reallocated = false;

    size_t cl = strlen(command);
    char * tmp = malloc(sizeof(char) * (cl + 1)); tmp[cl] = '\0';
    strncpy(tmp, command, cl);

    char * args = strtok(tmp, " ");

    switch(strlen(args)){
        case 4:
            if(strncmp("quit", args, 4) ==0 || strncmp("exit", args, 4) == 0){
                should_quit = 1;
                free(tmp);
                return 0;
            }

            #if LET_ME_SHOOT_MY_OWN_FOOT == 1

            if(strncmp("exec", args, 4) ==0){


                FILE * prog = popen(command + strlen(args),"r");
                free(tmp);
                return pclose(prog);
            }

            #endif
            
            //todo: inline file explorer
            if(strncmp("read", args, 4) ==0 || strncmp("open", args, 4) == 0){
                free(tmp);
                char * path = command + 5;
                mlyFile * new;
                new = readFile(path);
                if(new){
                    deallocateFile(inst,true);

                    inst = new;
                    //return (unsigned long)inst;
                    res->fileReference = (unsigned long)inst;
                    res->reallocated = true;
                    return 0;
                }else{
                    res->message = "FILE_NOT_FOUND";
                    return -1;
                }
            }

            if(strncmp("help", args, 4) == 0){
                res->message = "NO_IMPLEMENTATION";
                return -2;
            }

            if(strncmp("lint", args, 4) == 0){ // todo: determine from extension on read.
                // some of these can have overruns, todo: fix

                // otherwise we conflict with the C family
                if(strncmp(command + 5, "c", 1) == 0){
                    inst->lintMode = C;
                    free(tmp);
                    return 0;
                }
                
                if(strncmp(command + 5, "cs", 2) == 0 || strncmp(command + 5, "c#", 2) == 0){//todo: csharp as an alias
                    inst->lintMode = CS;
                }else if(strncmp(command + 5, "md", 2) == 0){ //todo: alias markdown
                    inst->lintMode = MD;
                }else if(strncmp(command + 5, "js", 2) == 0){
                    inst->lintMode = JS;
                }else if(strncmp(command + 5, "rs", 2) == 0){
                    inst->lintMode = RS;
                }else if(strncmp(command + 5, "py", 2) == 0){
                    inst->lintMode = PYTHON;
                }else if(strncmp(command + 5, "cxx", 3) == 0 || strncmp(command + 5, "cpp", 3) == 0 || strncmp(command + 5, "c++", 3) == 0){
                    inst->lintMode = CXX;
                }else if(strncmp(command + 5, "lua", 3) == 0){
                    inst->lintMode = LUA;
                }else if(strncmp(command + 5, "asm", 3) == 0){
                    inst->lintMode = ASSEMBLY_COMMON;
                }else if(strncmp(command + 5, "esm", 3) == 0){
                    inst->lintMode = ASSEMBLY_EM8196;
                }else if(strncmp(command + 5, "java", 4) == 0){
                    inst->lintMode = JAVA;
                }else if(strncmp(command + 5, "rust", 4) == 0){
                    inst->lintMode = RS;
                }else{
                    free(tmp);
                    res->message = "NO_LINTER_FOUND";
                    return -1;
                }
                free(tmp);
                return 0;
            }
        break;
        
        case 5:
            if(strncmp("mouse", args, 5) == 0){
                mouse_ev = (mouse_ev == BUTTON1_CLICKED ? 0: BUTTON1_CLICKED);
                free(tmp);
                return 0;
            }
        break;

        case 7:
            if(strncmp("setpath", args, 7) == 0){
                inst->savePath = malloc(sizeof(char) * (cl + 1));
                strncpy(inst->savePath, command + 8,cl - 7);
                free(tmp);
                return 0;
            }
        break;
    }
    
    free(tmp);
    
    res->message = "CMD_NOT_DEFINED";
    return -1;

}

char * append_char(char * line,char insertion,size_t pos){

    int s = 0;

    if(line == NULL) {line = ""; s = 1;}

    size_t len = strlen(line);

    char * newStr = malloc(sizeof(char) * (max(len,pos) + 2));
    newStr[max(len,pos) + 1] = '\0';

    size_t end = min(pos, len);

    strncpy(newStr, line ,end);
    if(pos<=len){
    newStr[end] = insertion;
    }

    strncpy(newStr + end + 1, line + end, len - end ); // i love how c lets me offset like this!

    if(pos > len){
        for(size_t i = 1; i < pos - len -1; i++){
            newStr[len + i] = ' '; // auto-fill with whitespace
        }
        newStr[pos] = insertion;

    }

    // officially leak free!!!!
    if(!s){
        free(line); // contingent on line actually being malloc'ed.
    }

    return newStr;
}

int GETCH_SEQUENTIAL_CODE(char c1,char c2,char c3,char c4){ 
    int input;
    if ((input = getch()) == c1) {
                if((input= getch()) == c2){
                    if((input= getch())== c3){
                        if((input= getch()) == c4){
                            if((input= getch()) == '~'){
                            return 1;
                    }else{
                        ungetch(input);
                    }
                }else{
                    ungetch(input);
                }             
            }else{
                ungetch(input);
            }
        }else{
            ungetch(input);
        }
    }else{
        ungetch(input);
    }
    return 0;
}
    
// called when bracket paste is triggered
int paste_read(WINDOW * win, mlyFile * inst,size_t * pos_x, size_t * pos_y){
    int scan;

    while(( scan = wgetch(win))){ // need to find the end character code in binary

        if(scan == '\x1b'){
            GETCH_SEQUENTIAL_CODE('[','2','0','1');
            break;
        }

        if(scan != '\n'){
            inst->buffer[*pos_y] = append_char(inst->buffer[*pos_y],scan,*pos_x);
            (*pos_x)++; // change what's at the LOCATION of pos_x, not the pointer itself.
        }else{
            insert_newline(inst, *pos_x, *pos_y);
            (*pos_y)++; // can overrun (if writing to a file that is literally THAT massive);
            (*pos_x) = 0;
        }
    }

    return 0;
}

char spinstate_base = '/';

int navmode = 0;

int cmd_pos = 0;
char * cmdline;

// LOAD DEV CONFIG 1 searches for profile_dev.mly in ./config.
// Otherwise, search ~/.config/.mly/user.conf
#define LOAD_DEV_CONFIG 1

// literally crashes without char * env[]. WHY?!?
int main(int argc, char ** argv, char * env[]){

    mlyFile * mainFile = {}; // initialized in stack purely so I can get zero pedantic warnings
    mly_result_t cmd_result = {0,false,"",0};

    if(argc >= 2){
        mainFile = readFile(argv[1]);
    }
    else if (argc==1){
        printf("%s\n", "no file provided, loading default...");
        mainFile = readFile("./test");
    }

    if(mainFile == NULL){
        if(argc >=2){
            // we really need true empty buffers
            mainFile = readFile("/dev/null");
            mainFile->savePath = argv[1];
        }else{
            mainFile = readFile("/dev/null");
            mainFile->savePath = "./emptyfile";
        }
    }

    printf("%s","\x1b[?2004h"); // enable bracketed paste

    cmdline = calloc(1, sizeof(char));

    WINDOW * window = initscr();
    //nodelay(window, TRUE);
    //timeout(1);


    start_color();
    keypad(window, TRUE);
    noecho();
    //nocbreak(); // breaks keypad
    raw();
    curs_set(1);
    setlocale(LC_ALL, "");

    init_pair(1, COLOR_BLUE,COLOR_BLACK);
    init_pair(2, COLOR_WHITE,COLOR_RED);
    init_pair(3, COLOR_MAGENTA,COLOR_BLACK);
    init_color(32, 500, 500,500);
    init_pair(4, 32,COLOR_BLACK);

    wclear(window);


    while (true) {

        unsigned int mx = getmaxx(window);
        unsigned int my = getmaxy(window);

        spinstate_base = spinner(spinstate_base);
        box(window, 0, 0);
        mvprintw(0, 1, "%c mly v%s",spinstate_base,ver);

        if(should_quit){
            endwin();
            deallocateFile(mainFile,true);
            // disable print bracketing
            printf("%s","\x1b[?2007h");
            printf("Thank you for using %s!\n",PROGRAM_NAME); // may want to remove later.
            return 0;
        }

        int fnamesize = strlen(mainFile->savePath);
        char * flag = "";
        if(mainFile->fflags & FILE_CHANGES_UNSAVED){
            flag = "*";
        }
        
        mousemask(mouse_ev, &m_result);
        mvprintw(0, mx/2 - fnamesize - 12, "[%sFile: %s]",flag,mainFile->savePath);
        mvprintw(0, mx - 16, "[Line:%lu/%lu]",cy,mainFile->lines);

        wattron(window, COLOR_PAIR(1));
        mvprintw(my-1, 16, "%s", cmdline);
        wattroff(window, COLOR_PAIR(1));

        if(cy >= my - 2){
            mainFile->offsetY = cy - (my - 3);
            mvprintw(my-1, mx - 12, "^OFFSET:%lu",mainFile->offsetY);
        }else{
            mainFile->offsetY = 0;
        }

        if(cx >= mx - 10){
            mainFile->offsetX = cx - (mx - 11);
            mvprintw(my-1, mx - 24, ">OFFSET:%lu",mainFile->offsetX);
        }else{
            mainFile->offsetX = 0;
        }

        if(cmd_result.lastCode < 0 && strlen(cmdline) == 0){
            wattron(window, COLOR_PAIR(2));
            mvprintw(my-1, 16, "command returned error: %s (%i)",cmd_result.message,cmd_result.lastCode);
            wattroff(window, COLOR_PAIR(2));
        }

        // text buffer
        
        for (unsigned int ln = 1; ln < my - 1; ln++) {

            char * ref;

            if(ln + mainFile->offsetY-1 < mainFile->lines){
                ref = mainFile->buffer[ln + mainFile->offsetY -1];
            }else{
                ref = "";
            }

            
            if(ln + mainFile->offsetY> mainFile->lines){
                wattron(window, COLOR_PAIR(4)); // make lines that aren't actually in the buffer grey.
            }
            
            mvprintw(ln, 1, "%lu",ln + mainFile->offsetY);
            
            if(ln + mainFile->offsetY> mainFile->lines){
                wattroff(window, COLOR_PAIR(4));
            }
            size_t szt = strlen(ref);

            switch (ref[0]) {
                case '#':
                    wattron(window, COLOR_PAIR(1));
                break;
                case '/':
                    wattron(window, COLOR_PAIR(3));
                    break;
            }

            if(szt > mx - 11){
                wattron(window, COLOR_PAIR(3));
                mvaddstr(ln,mx - 5,"\u00AB");
                wattroff(window, COLOR_PAIR(3));
            }

            for(unsigned int i = 5; i < mx - 5; i++){
                size_t loc = i-5 + mainFile->offsetX;
                if(loc < szt){
                    mvaddch(ln, i, ref[loc]);
                }
            }
            //mvprintw(ln, 5, "%s",ref);

            switch (ref[0]) {
                case '#':
                    wattroff(window, COLOR_PAIR(1));
                break;
                case '/':
                    wattroff(window, COLOR_PAIR(3));
                    break;
            }

        }
        
        char * fmt = "";
        switch (navmode) {
            case 0:
            if(strlen(cmdline) > 0){
            fmt = "EDITOR (cmd:)";
            }else {
            fmt = "EDITOR";
            }
            if (mouse_ev == BUTTON1_CLICKED && strlen(cmdline) > 0){
                fmt = "MOUSED (cmd:)";
            }else if (mouse_ev == BUTTON1_CLICKED) {
                fmt = "MOUSED CURSOR";
            }
            break;
            case 1:
            if(mainFile->fflags & FILE_CHANGES_UNSAVED){
            fmt = "(UNSAVED) CMD:";
            }else{
                fmt = "CMD:";
            }
            break;
        }

        mvprintw(my - 1, 2, "%s",fmt);

        int input;

        if(navmode == 0){
            input = mvgetch(cy + 1 - mainFile->offsetY,cx + 5 - mainFile->offsetX);
        }else{
            input = mvgetch(my - 1,cmd_pos +16);
        }

    if(navmode == 0){

        MEVENT ev;

        size_t ppage_verify = max( cy -  my - 2, 0);

        if(ppage_verify > cy){
            // overflow ocurred
            ppage_verify = 0;
        }

        switch(input){

        case '\x1b':
            if(GETCH_SEQUENTIAL_CODE('[', '2', '0', '0')){
                paste_read(window, mainFile, &cx, &cy);
                mainFile->fflags |= FILE_CHANGES_UNSAVED;
            }
        break;

        case CTRL_S:
            saveFile(mainFile);
        break;

        case KEY_UP:
            if(cy > 0){
            cy--;
            }
        break;

        case KEY_DOWN:
            if(cy < mainFile->lines-1){
                cy++;
            }
        break;
        case KEY_RIGHT:
        if(cx < mx -1){
            cx++;
        }
        break;

        case KEY_LEFT:
            if(cx > 0){
                cx--;
            }
            break;

        case KEY_HOME:
            cx = 0;
        break;

        case KEY_END:
            cx = strlen(mainFile->buffer[cy]);
        break;

        case KEY_MOUSE:
            getmouse(&ev);
            if(ev.bstate == BUTTON1_CLICKED){ // remember, we use an offset cursor already, so we need to subtract ON TOP of use the offset to make this operation screen-relative.
                cx = (ev.x + mainFile->offsetX -5 > ev.x + mainFile->offsetX ? 5 : ev.x + mainFile->offsetX - 5); // prevent underflow
                cy = (ev.y + mainFile->offsetY -1 > ev.y + mainFile->offsetY ? 0 : ev.y + mainFile->offsetY - 1);
            }
        break;
        
        case KEY_ENTER: // doesn't do anything? Only \n works.
        break;

        case KEY_DC:
            if(strlen(mainFile->buffer[cy]) == 0){
                if(cy == 0 && mainFile->lines > 1){
                    remove_newline(mainFile, cx, cy+1);
                }else{
                    remove_newline(mainFile, cx, cy);
                }
                mainFile->fflags |= FILE_CHANGES_UNSAVED;
                if(cy == mainFile->lines){
                    cy--;
                }
                break;
            }
            mainFile->buffer[cy] = rm_char(mainFile->buffer[cy], cx + 1);
            mainFile->fflags |= FILE_CHANGES_UNSAVED;
            break;

        case KEY_BACKSPACE:
            if(cx <= 0){
                cx = remove_newline(mainFile, cx, cy);
                mainFile->fflags |= FILE_CHANGES_UNSAVED;
                if(cy > 0 ){
                    cy--;
                }
                break;
            }
            mainFile->buffer[cy] = rm_char(mainFile->buffer[cy], cx);
            mainFile->fflags |= FILE_CHANGES_UNSAVED;
            cx--;
            break;

        case '\n':
            //same as KEY_ENTER
            insert_newline(mainFile, cx, cy);
            cy++;
            mainFile->fflags |= FILE_CHANGES_UNSAVED;
        break;
        
        // CTRL-X = 24
        case CTRL_X:
            navmode=1;
        break;

        case KEY_NPAGE:
            if(cy + my -2  < mainFile->lines){
                cy += my - 2;
            }else{
                cy = mainFile->lines -1;
            }
        break;
        
        case KEY_PPAGE:
            cy = ppage_verify;
        break;

        case TERM_TAB:
            for(int i = 0; i < TAB_SPACES; i++){
                mainFile->buffer[cy] = append_char(mainFile->buffer[cy], ' ', cx);
                mainFile->fflags |= FILE_CHANGES_UNSAVED;
                cx++;
            }
        break;

        default:
            if(isascii(input)){
                mainFile->buffer[cy] = append_char(mainFile->buffer[cy], input, cx);
                mainFile->fflags |= FILE_CHANGES_UNSAVED;
                cx++;
            }
            break;
        }
    } else if (navmode == 1){

        switch (input) {

        case ENTER_OR_CTRL_J:
            
            cmd_result.lastCode = cmdparse(cmdline,env,mainFile,&cmd_result);

            if (cmd_result.reallocated){
                mainFile = (mlyFile*)cmd_result.fileReference;
                navmode = 0;
            }
            cmd_pos = 0;

                // how very secure /s.
                // WILL break things later.
                free(cmdline);

            cmdline = calloc(1, sizeof(char));
        break;

        case KEY_HOME:
            cmd_pos = 0;
        break;

        case KEY_END:
            cmd_pos = strlen(cmdline);
        break;
        

        case KEY_RIGHT:
        if(cmd_pos){
            cmd_pos++;
        }
        break;

        case KEY_LEFT:
            if(cmd_pos > 0){
                cmd_pos--;
            }
            break;

        case CTRL_X:
            navmode=0;
        break;

        case KEY_DC:
            cmdline = rm_char(cmdline, cmd_pos + 1);
            break;

        case KEY_BACKSPACE:
            if(cmd_pos <= 0){
                break;
            }
            cmdline = rm_char(cmdline, cmd_pos);
            cmd_pos--;
            break;

            default:
            if(isascii(input)){ // < mx honestly does NOTHING.
                cmdline = append_char(cmdline, input, cmd_pos);
                cmd_pos++;
            }
            break;
        }

    }

        wrefresh(window);
        wclear(window);
    }
}