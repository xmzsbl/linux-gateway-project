from pathlib import Path
import subprocess
root = Path(__file__).resolve().parent
# 保留已验证的单次转发器，新程序在外层执行有限重试。
wrapper = '''/* 每次运行最多确认一条记录；失败时有限重试，不是常驻队列服务。 */
#include <stdio.h>
#include <unistd.h>
#define main forward_once_main
#include "forward_once.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s DATABASE\\n", argv[0]);
        return 1;
    }
    for (int attempt = 1; attempt <= 10; attempt++) {
        printf("attempt: %d/10\\n", attempt);
        fflush(stdout);
        if (forward_once_main(argc, argv) == 0) return 0;
        if (attempt < 10) {
            fprintf(stderr, "retry: wait 2 seconds\\n");
            sleep(2);
        }
    }
    fprintf(stderr, "retry exhausted: stop; unconfirmed records remain pending\\n");
    return 1;
}
'''
# 不交付include .c技巧：生成单独完整文件，仅将原main改为辅助函数。
original=(root/'forward-once-reference'/'forward_once.c').read_text(encoding='utf-8')
assert original.count('int main(int argc, char **argv)')==1
core=original.replace('int main(int argc, char **argv)', 'static int forward_once_main(int argc, char **argv)')
main=wrapper[wrapper.index('int main(int argc, char **argv)'):]
(root/'forward_retry.c').write_text(core+'\n'+main,encoding='utf-8',newline='\n')
# 单独运行相同重试控制逻辑，用故障替身测试，不能冒充网络集成。
testdir=root/'retry-control-test'
testdir.mkdir(exist_ok=True)
for name, failures, expected in [('recover',2,0),('exhaust',99,1)]:
    stub='#include <stdio.h>\nstatic int calls=0;\nstatic unsigned int sleep(unsigned int x){return x;}\nstatic int forward_once_main(int argc,char **argv){(void)argc;(void)argv;return ++calls <= '+str(failures)+';}\n'
    path=testdir/(name+'.c')
    path.write_text(stub+main,encoding='utf-8')
    exe=testdir/(name+'.exe')
    subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(path),'-o',str(exe)],check=True)
    r=subprocess.run([str(exe),'test.db'],capture_output=True,text=True)
    assert r.returncode==expected,(r.stdout,r.stderr)
    assert r.stdout.count('attempt:')==(3 if name=='recover' else 10)
    print('PASS retry control:',name,'exit=',r.returncode)
print('Generated forward_retry.c; full Linux networking/SQLite execution awaits Ubuntu.')
