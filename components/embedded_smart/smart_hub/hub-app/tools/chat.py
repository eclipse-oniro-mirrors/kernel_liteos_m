"""在电脑上与家庭中枢里的 Agent 对话。

Agent 的本地接口只监听板子上的 127.0.0.1:8766，电脑需要先做端口转发（每次 hdc 服务重启或板子重启后要重做）：
    hdc fport tcp:8766 tcp:8766

用法：
    python chat.py 你好                  发送一句话：边执行边显示过程（调用了什么工具、想了什么），回答逐段出现
    python chat.py                       进入多轮对话：逐行输入，输入"退出"或按 Ctrl+C 结束
    python chat.py --health              查看 Agent 状态
    python chat.py --cancel              中止当前这次回答
    python chat.py --final 你好          只输出最后的回答文字，不显示过程（给脚本用）

Agent 有些操作（例如读取文件）会先请求许可，有时也会向你提问。出现时这里会停下来问你，你的回答会传回给 Agent。

同一次应用运行期间，Agent 记得之前说过的话（多轮上下文）。
"""
import json
import sys
import urllib.error
import urllib.request

BASE_URL = 'http://127.0.0.1:8766'
EXIT_WORDS = ('exit', 'quit', '退出')
# 一次回答里可能包含多次工具调用，等待上限放宽
TIMEOUT = 600
# 许可请求里各种操作的中文说明；表里没有的按原名显示
PERMISSION_TEXT = {
    'read': '读取文件', 'write': '写入文件', 'edit': '修改文件',
    'bash': '执行命令', 'glob': '查找文件', 'grep': '搜索文件内容',
    'webfetch': '访问网页', 'websearch': '搜索网页',
}


def open_request(path, body=None):
    """向接口发一个请求并返回响应：body 为 None 时是 GET，否则以 JSON 发送 POST"""
    data = None if body is None else json.dumps(body, ensure_ascii=False).encode('utf-8')
    request = urllib.request.Request(BASE_URL + path, data=data,
                                     method='GET' if data is None else 'POST')
    request.add_header('content-type', 'application/json; charset=utf-8')
    try:
        return urllib.request.urlopen(request, timeout=TIMEOUT)
    except urllib.error.HTTPError as error:
        # 接口用状态码表示"未就绪""正忙"等情况，原因写在响应正文里
        raise RuntimeError(json.loads(error.read().decode('utf-8')).get('error', '请求失败（%d）' % error.code))
    except urllib.error.URLError:
        raise RuntimeError('连不上 127.0.0.1:8766。请确认应用已在板子上启动，'
                           '并且已执行端口转发：hdc fport tcp:8766 tcp:8766')


def call(path, body=None):
    """调用一个接口并返回 JSON 结果"""
    with open_request(path, body) as response:
        return json.loads(response.read().decode('utf-8'))


def send_final(text):
    """只取最后的回答"""
    reply = call('/message', {'text': text})
    if not reply.get('ok'):
        raise RuntimeError(reply.get('error', '请求失败'))
    return reply.get('reply', '')


def stream(text, on_event):
    """流式发送：过程事件一到就交给 on_event，返回最后的 done 事件"""
    with open_request('/message', {'text': text, 'stream': True}) as response:
        for raw in response:
            line = raw.decode('utf-8').rstrip('\r\n')
            if not line.startswith('data:'):
                continue
            event = json.loads(line[5:].strip())
            on_event(event)
            if event.get('type') == 'done':
                return event
    raise RuntimeError('连接提前断开，没有收到结束事件')


def answer_permission(request_id, reply):
    """回答一条许可请求：reply 为 once（允许这一次）、always（以后都允许）、reject（拒绝）"""
    call('/permission', {'id': request_id, 'reply': reply})


def answer_question(request_id, answers=None):
    """回答 Agent 的提问：answers 是每个问题选中的内容；不给表示不回答"""
    body = {'id': request_id, 'reject': True} if answers is None else {'id': request_id, 'answers': answers}
    call('/question', body)


def clip(text, limit=200):
    """压成一行并截短，过长的内容只留开头"""
    text = ' '.join(str(text).split())
    return text if len(text) <= limit else '%s…（共 %d 字）' % (text[:limit], len(text))


def ask(prompt):
    """向使用者提问；输入已经结束、没有人会回答时返回 None"""
    try:
        return input(prompt).strip()
    except EOFError:
        return None


class Console:
    """把过程事件打印到屏幕：工具调用、思考各占一行，回答文字边到边输出；许可请求和提问由使用者回答"""

    def __init__(self):
        # 正在输出的内容种类：'answer' 是回答文字，'think' 是思考
        self.mode = None
        # 已经打印过标题的工具调用，以及各自已经显示过的参数
        self.tool_started = set()
        self.inputs = {}
        # 还没有回答的许可请求和提问：编号 → 种类。使用者中途离开时，这些要替他拒绝
        self.pending = {}

    def end_block(self):
        """结束正在输出的那一段文字"""
        if self.mode is not None:
            print()
            self.mode = None

    def on_event(self, event):
        kind = event.get('type')
        if kind == 'delta':
            if self.mode != 'answer':
                self.end_block()
                self.mode = 'answer'
            print(event.get('delta', ''), end='', flush=True)
        elif kind == 'reasoning':
            if self.mode != 'think':
                self.end_block()
                self.mode = 'think'
                print('  [思考] ', end='', flush=True)
            print(event.get('delta', ''), end='', flush=True)
        elif kind == 'tool':
            self.on_tool(event)
        elif kind == 'status':
            if event.get('status') == 'retry':
                self.end_block()
                print('  [重试] 第 %s 次：%s' % (event.get('attempt'), clip(event.get('message', ''), 120)))
            elif event.get('status') == 'aborted':
                self.end_block()
                print('  [已中止]')
        elif kind == 'permission':
            self.on_permission(event)
        elif kind == 'question':
            self.on_question(event)
        elif kind == 'error':
            self.end_block()
            print('  [出错] %s' % event.get('message', ''))

    def on_tool(self, event):
        call_id = event.get('callId') or event.get('tool')
        tool = event.get('tool', '')
        # 同一轮里可能有几个工具同时执行，每行都带上工具名，才分得清是哪一个
        if event.get('status') in ('pending', 'running'):
            if call_id not in self.tool_started:
                self.tool_started.add(call_id)
                self.end_block()
                self.inputs[call_id] = event.get('input', '')
                print('  [工具] %s  %s' % (tool, clip(event.get('input', ''), 160)))
            elif event.get('input') and event['input'] != self.inputs.get(call_id):
                # 开始时参数还没生成完，这里是补上的完整参数
                self.inputs[call_id] = event['input']
                print('         参数：%s' % clip(event['input'], 160))
            return
        self.end_block()
        if call_id not in self.tool_started:
            self.tool_started.add(call_id)
            print('  [工具] %s' % tool)
        if event.get('status') == 'error':
            print('         %s 出错：%s' % (tool, clip(event.get('error', ''), 200)))
        else:
            print('         %s 的结果：%s' % (tool, clip(event.get('output', ''), 200)))

    def on_permission(self, event):
        props = event.get('properties', {})
        meta = props.get('metadata') or {}
        target = (meta.get('filePath') or meta.get('file_path') or meta.get('command')
                  or meta.get('url') or meta.get('query') or '、'.join(props.get('patterns') or []))
        name = props.get('permission', '')
        what = PERMISSION_TEXT.get(name, name or '执行操作')
        self.end_block()
        print('  [Agent 请求许可] %s  %s' % (what, clip(target, 200)))
        choice = ask('      允许吗？回车=允许这一次，a=以后都允许，n=拒绝：')
        # 没有人回答时按拒绝处理：许可只能由人明确给出
        reply = 'reject' if choice is None else {'a': 'always', 'n': 'reject'}.get(choice.lower(), 'once')
        print('      已选择：%s' % {'always': '以后都允许', 'reject': '拒绝'}.get(reply, '允许这一次'))
        self.settle('permission', props.get('id'), lambda: answer_permission(props.get('id'), reply))

    def on_question(self, event):
        props = event.get('properties', {})
        request_id = props.get('id')
        self.end_block()
        print('  [Agent 提问]')
        answers = []
        for index, question in enumerate(props.get('questions') or [], 1):
            options = question.get('options') or []
            print('      %d. %s' % (index, question.get('question', '')))
            for number, option in enumerate(options, 1):
                description = option.get('description')
                print('         %d) %s%s' % (number, option.get('label', ''),
                                               '  —  %s' % description if description else ''))
            text = ask('      请输入编号（可以自己写答案；多个用逗号分隔；直接回车表示不回答）：')
            if not text:
                # 有一题不回答（或者已经没有人能回答），整次提问都按"不回答"处理
                self.settle('question', request_id, lambda: answer_question(request_id))
                return
            labels = [str(option.get('label', '')) for option in options]
            picks = [part.strip() for part in text.split(',') if part.strip()]
            answers.append([labels[int(part) - 1] if part.isdigit() and 1 <= int(part) <= len(labels) else part
                            for part in picks])
        print('      已回答：%s' % '；'.join('、'.join(answer) for answer in answers))
        self.settle('question', request_id, lambda: answer_question(request_id, answers))

    def settle(self, kind, request_id, send):
        """把回答传回去；传不回去（例如已经超时）时说明原因"""
        self.pending.pop(request_id, None)
        try:
            send()
        except RuntimeError as error:
            print('      回答没有送达：%s' % error)

    def abandon(self):
        """使用者中途离开：还没回答的请求全部拒绝，Agent 不会因此一直等下去"""
        for request_id in list(self.pending):
            kind = self.pending[request_id]
            self.settle(kind, request_id,
                        lambda: answer_question(request_id) if kind == 'question'
                        else answer_permission(request_id, 'reject'))


def show(text):
    """流式发送一句话并在屏幕上显示过程；成功返回 0，失败返回 1"""
    console = Console()

    def on_event(event):
        kind = event.get('type')
        if kind in ('permission', 'question'):
            console.pending[event.get('properties', {}).get('id')] = kind
        console.on_event(event)

    try:
        done = stream(text, on_event)
    finally:
        console.abandon()
    console.end_block()
    if not done.get('ok'):
        print('没有收到回答：%s' % done.get('error', '请求失败'))
        return 1
    if not done.get('events'):
        print('（这一轮没有收到过程事件，只拿到了最终回答）')
    return 0


def main():
    # 回答里可能有控制台显示不了的字符，用替代符号显示而不是报错退出
    sys.stdout.reconfigure(errors='replace')
    args = sys.argv[1:]
    final_only = False
    while args and args[0].startswith('--') and args[0] not in ('--health', '--cancel'):
        if args[0] == '--final':
            final_only = True
        else:
            print('不认识的选项：%s' % args[0])
            return 2
        args = args[1:]
    try:
        if args == ['--health']:
            health = call('/health')
            print('Agent 状态：%s，可对话：%s，正忙：%s' % (health.get('state'), health.get('ok'), health.get('busy')))
            return 0
        if args == ['--cancel']:
            call('/cancel', {})
            print('已请求中止当前这次回答')
            return 0
        if args:
            if final_only:
                print(send_final(' '.join(args)))
                return 0
            return show(' '.join(args))
        print('已连接。输入一句话后回车发送，输入"退出"结束。')
        while True:
            try:
                text = input('> ').strip()
            except EOFError:
                break
            if not text:
                continue
            if text.lower() in EXIT_WORDS:
                break
            try:
                if text.startswith('--final '):
                    print(send_final(text[len('--final '):].strip()))
                else:
                    show(text)
            except RuntimeError as error:
                print('没有收到回答：%s' % error)
        return 0
    except KeyboardInterrupt:
        print('\n已停止等待。可以用 --cancel 中止 Agent 正在进行的这一轮。')
        return 130
    except RuntimeError as error:
        print(error)
        return 1


if __name__ == '__main__':
    sys.exit(main())
