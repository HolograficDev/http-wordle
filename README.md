Как работать с репозиторием WORDLE (клиентская часть)

Репозиторий: https://github.com/HolograficDev/http-wordle
Твоя ветка: client. Серверная ветка server — это отдельный проект, её не трогаем и никогда с твоей веткой не сливаем.

Один раз, подготовка

Зарегистрируйся на github.com и пришли свой ник владельцу репозитория. Он добавит тебя, а ты примешь приглашение (оно придёт на почту или будет на github.com/HolograficDev/http-wordle/invitations).
Установи Git for Windows (https://git-scm.com/download/win, все настройки по умолчанию). Открой PowerShell и выполни:
git --version
git config --global user.name "Твоё Имя"
git config --global user.email "почта@от-github.com"
Скачай только свою ветку в новую папку:
git clone -b client --single-branch https://github.com/HolograficDev/http-wordle.git wordle-client
cd wordle-client

При первом обращении откроется браузер для входа в GitHub, войди и разреши доступ.

Включи защиту от случайного слияния веток (обязательно):
git config core.hooksPath .githooks
Проверь: команда git branch должна показать * client.

Первый раз: добавь свой проект

Создай или скопируй проект WPF (решение Visual Studio) внутрь папки wordle-client.
До первого коммита открой файл .gitignore в этой папке и добавь в конец строки:
bin/
obj/
*.user

Без этого в репозиторий попадут папки сборки.

Сохрани и отправь:
git add .
git status
git commit -m "Клиент: начальный проект WPF"
git push

Команда git status перед коммитом покажет, что именно уйдёт: папок bin и obj там быть не должно.

Каждый день

git pull                     # забрать свежее с GitHub
  ...работаешь в Visual Studio...
git status                   # что изменилось
git add .                    # подготовить изменения
git commit -m "Что сделано"  # сохранить, сообщение коротко и по делу
git push                     # отправить на GitHub

Удобное правило: git pull в начале работы, git commit и git push в конце.

Правила

Работаешь только на ветке client. Не переключайся на server и не делай git merge server.
Не используй --no-verify и git push --force.
Если Visual Studio предлагает создать ветку или слить ветки, отказывайся. Встроенной панелью Git пользоваться можно, но проверяй, что внизу окна написано client.

Если что-то пошло не так

rejected или failed to push: на GitHub есть изменения, которых нет у тебя. Выполни git pull, затем снова git push.
fatal: not a git repository: ты не в папке wordle-client. Перейди в неё командой cd.
В терминале появилось «ОШИБКА: эти ветки нельзя сливать»: ты пытался слить server и client. Верни всё командой git merge --abort и ничего не сливай.
Не получается войти в GitHub: войди в аккаунт в браузере и повтори git push.
Остальное можно посмотреть в файле docs/GIT_GUIDE.md в ветке server, раздел «Частые проблемы».

Подключение к серверу

Сервер слушает HTTP по порту 8080 (его можно изменить в окне сервера). Если сервер запущен на твоём компьютере, адрес http://localhost:8080, если на чужом, то http://IP-ТОГО-КОМПЬЮТЕРА:8080. Формат запросов и ответов (спецификацию API) пришлёт автор сервера отдельным файлом.
