import http.server
import socketserver
import random
from datetime import datetime

PORT = 8080

class RandomNumberHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        """Обработка GET запросов"""
        self.send_random_number()
    
    def do_POST(self):
        """Обработка POST запросов"""
        self.send_random_number()
    
    def do_PUT(self):
        """Обработка PUT запросов"""
        self.send_random_number()
    
    def do_HEAD(self):
        """Обработка HEAD запросов"""
        self.send_random_number(include_body=False)
    
    def send_random_number(self, include_body=True):
        """Генерирует и отправляет случайное число"""
        # Генерируем случайное число от 10 до 50
        random_number = random.randint(10, 50)
        
        # Отправляем успешный статус
        self.send_response(200)
        
        # Устанавливаем заголовки CORS для доступа из браузера
        self.send_header('Access-Control-Allow-Origin', '*')
        self.send_header('Access-Control-Allow-Methods', 'GET, POST, PUT, HEAD, OPTIONS')
        self.send_header('Access-Control-Allow-Headers', '*')
        
        # Отправляем заголовок типа контента
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        
        # Если это HEAD запрос, не отправляем тело
        if not include_body:
            self.end_headers()
            return
            
        # Отправляем заголовок Content-Length
        response_text = str(random_number)
        self.send_header('Content-Length', str(len(response_text)))
        self.end_headers()
        
        # Отправляем само число
        self.wfile.write(response_text.encode('utf-8'))
    
    def do_OPTIONS(self):
        """Обработка OPTIONS запросов для CORS"""
        self.send_response(200)
        self.send_header('Access-Control-Allow-Origin', '*')
        self.send_header('Access-Control-Allow-Methods', 'GET, POST, PUT, HEAD, OPTIONS')
        self.send_header('Access-Control-Allow-Headers', '*')
        self.send_header('Content-Length', '0')
        self.end_headers()

# Создаем обработчик сервера
handler = RandomNumberHandler

# Запускаем сервер
with socketserver.TCPServer(("", PORT), handler) as httpd:
    print(f"Сервер запущен на http://localhost:{PORT}")
    print(f"Нажмите Ctrl+C для остановки")
    
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nСервер остановлен")