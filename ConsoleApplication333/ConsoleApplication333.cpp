#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <limits>
#include <algorithm>
#include <sstream>
#include <cctype>
#include <memory>
#include <stdexcept>
#include <cmath>
#define NOMINMAX
#include <windows.h>

class BankException : public std::runtime_error {
public:
    BankException(const std::string& message) : std::runtime_error(message) {}
};

class ClientNotFoundException : public BankException {
public:
    ClientNotFoundException(const std::string& name)
        : BankException("Клиент '" + name + "' не найден") {
    }
};

class DepositTypeNotFoundException : public BankException {
public:
    DepositTypeNotFoundException(const std::string& name)
        : BankException("Тип вклада '" + name + "' не найден") {
    }
};

class InvalidAmountException : public BankException {
public:
    InvalidAmountException(const std::string& message)
        : BankException("Некорректная сумма: " + message) {
    }
};

class InvalidInputException : public BankException {
public:
    InvalidInputException(const std::string& message)
        : BankException("Некорректный ввод: " + message) {
    }
};

class AlreadyExistsException : public BankException {
public:
    AlreadyExistsException(const std::string& message)
        : BankException("Уже существует: " + message) {
    }
};

class IInterestCalculationStrategy {
public:
    virtual ~IInterestCalculationStrategy() = default;
    virtual double calculateInterest(double amount, double rate) const = 0;
    virtual std::string getDescription() const = 0;
    virtual IInterestCalculationStrategy* clone() const = 0;
};

class IValidatable {
public:
    virtual ~IValidatable() = default;
    virtual bool isValid() const = 0;
    virtual std::string getValidationMessage() const = 0;
};

class SimpleInterestStrategy : public IInterestCalculationStrategy {
public:
    double calculateInterest(double amount, double rate) const override {
        return amount * rate / 100.0;
    }

    std::string getDescription() const override {
        return "Простой процент (годовой)";
    }

    SimpleInterestStrategy* clone() const override {
        return new SimpleInterestStrategy(*this);
    }
};

class CompoundInterestStrategy : public IInterestCalculationStrategy {
private:
    int periodsPerYear_;

public:
    CompoundInterestStrategy(int periodsPerYear = 12)
        : periodsPerYear_(periodsPerYear) {
        if (periodsPerYear <= 0) {
            throw InvalidInputException("Количество периодов должно быть положительным");
        }
    }

    double calculateInterest(double amount, double rate) const override {
        double monthlyRate = rate / 100.0 / periodsPerYear_;
        double total = amount * pow(1 + monthlyRate, periodsPerYear_);
        return total - amount;
    }

    std::string getDescription() const override {
        return "Сложный процент (ежемесячная капитализация)";
    }

    CompoundInterestStrategy* clone() const override {
        return new CompoundInterestStrategy(*this);
    }
};

class DepositType : public IValidatable {
private:
    std::string name_;
    double interestRate_;
    double openingBonus_;  // Фиксированная бонусная сумма при открытии вклада
    std::unique_ptr<IInterestCalculationStrategy> strategy_;

public:
    DepositType(const std::string& name, double rate,
        double openingBonus = 0.0,
        IInterestCalculationStrategy* strategy = nullptr)
        : name_(name), interestRate_(rate), openingBonus_(openingBonus) {

        if (name.empty()) {
            throw InvalidInputException("Название вклада не может быть пустым");
        }

        if (rate < 0 || rate > 1000) {
            throw InvalidInputException("Процентная ставка должна быть от 0 до 1000");
        }

        if (openingBonus < 0) {
            throw InvalidInputException("Бонус при открытии не может быть отрицательным");
        }

        if (strategy) {
            strategy_.reset(strategy->clone());
        }
        else {
            strategy_.reset(new SimpleInterestStrategy());
        }
    }

    const std::string& getName() const { return name_; }
    double getInterestRate() const { return interestRate_; }
    double getOpeningBonus() const { return openingBonus_; }

    double calculateInterest(double amount) const {
        if (amount <= 0) {
            throw InvalidAmountException("Сумма должна быть положительной");
        }
        return strategy_->calculateInterest(amount, interestRate_);
    }

    const IInterestCalculationStrategy* getStrategy() const {
        return strategy_.get();
    }

    bool isValid() const override {
        return !name_.empty() && interestRate_ >= 0 && interestRate_ <= 1000 && openingBonus_ >= 0;
    }

    std::string getValidationMessage() const override {
        if (name_.empty()) return "Название вклада не может быть пустым";
        if (interestRate_ < 0) return "Процентная ставка не может быть отрицательной";
        if (interestRate_ > 1000) return "Процентная ставка слишком высока";
        if (openingBonus_ < 0) return "Бонус при открытии не может быть отрицательным";
        return "Валидация пройдена";
    }

    void setStrategy(std::unique_ptr<IInterestCalculationStrategy> strategy) {
        if (!strategy) {
            throw InvalidInputException("Стратегия не может быть пустой");
        }
        strategy_ = std::move(strategy);
    }

    bool operator==(const std::string& otherName) const {
        return name_ == otherName;
    }

    void displayInfo() const {
        std::cout << "Вклад: " << name_
            << ", Ставка: " << interestRate_ << "%"
            << ", Бонус при открытии: " << std::fixed << std::setprecision(2) << openingBonus_
            << ", Стратегия: " << strategy_->getDescription();
    }
};

class Person {
protected:
    std::string firstName_;

public:
    Person(const std::string& firstName) : firstName_(firstName) {
        if (firstName.empty()) {
            throw InvalidInputException("Имя не может быть пустым");
        }
    }

    virtual ~Person() = default;

    const std::string& getFirstName() const { return firstName_; }

    virtual void displayInfo() const {
        std::cout << "Имя: " << firstName_;
    }

    bool operator==(const std::string& otherName) const {
        return firstName_ == otherName;
    }
};

class Client : public Person, public IValidatable {
private:
    double depositAmount_;
    double initialDepositAmount_;  // Сумма, внесенная клиентом (без бонуса)
    DepositType* depositType_;

public:
    Client(const std::string& firstName)
        : Person(firstName), depositAmount_(0), initialDepositAmount_(0), depositType_(nullptr) {
    }

    void openDeposit(double amount, DepositType* type) {
        if (amount <= 0) {
            throw InvalidAmountException("Сумма вклада должна быть положительной");
        }

        if (!type) {
            throw InvalidInputException("Тип вклада не может быть пустым");
        }

        if (depositType_ != nullptr) {
            throw AlreadyExistsException("У клиента уже есть открытый вклад");
        }

        initialDepositAmount_ = amount;
        depositAmount_ = amount + type->getOpeningBonus();  // Добавляем бонус к сумме вклада
        depositType_ = type;
    }

    double getDepositAmount() const { return depositAmount_; }
    double getInitialDepositAmount() const { return initialDepositAmount_; }
    DepositType* getDepositType() const { return depositType_; }

    bool hasDeposit() const {
        return depositType_ != nullptr && depositAmount_ > 0;
    }

    double calculateInterest() const {
        if (!hasDeposit()) {
            return 0.0;
        }
        return depositType_->calculateInterest(depositAmount_);
    }

    void displayInfo() const override {
        Person::displayInfo();
        if (hasDeposit()) {
            std::cout << ", Вклад: " << depositType_->getName()
                << ", Внесенная сумма: " << std::fixed << std::setprecision(2)
                << initialDepositAmount_
                << ", Бонус: " << std::fixed << std::setprecision(2)
                << depositType_->getOpeningBonus()
                << ", Общая сумма: " << std::fixed << std::setprecision(2)
                << depositAmount_;
        }
    }

    bool isValid() const override {
        return !firstName_.empty() && depositAmount_ >= 0 && initialDepositAmount_ >= 0;
    }

    std::string getValidationMessage() const override {
        if (firstName_.empty()) return "Имя клиента не может быть пустым";
        if (depositAmount_ < 0) return "Сумма вклада не может быть отрицательной";
        if (initialDepositAmount_ < 0) return "Внесенная сумма не может быть отрицательной";
        return "Валидация пройдена";
    }
};

class Bank {
private:
    static Bank* instance;
    std::vector<std::unique_ptr<DepositType>> depositTypes;
    std::vector<std::unique_ptr<Client>> clients;

    Bank() {}

public:
    static Bank* getInstance() {
        if (instance == nullptr) {
            instance = new Bank();
        }
        return instance;
    }

    ~Bank() = default;

    Bank(const Bank&) = delete;
    Bank& operator=(const Bank&) = delete;

    void addDepositType(const std::string& name, double rate, double bonus = 0.0,
        IInterestCalculationStrategy* strategy = nullptr) {
        std::string lowerName = toLower(name);
        auto it = std::find_if(depositTypes.begin(), depositTypes.end(),
            [&lowerName](const std::unique_ptr<DepositType>& type) {
                return toLower(type->getName()) == lowerName;
            });

        if (it != depositTypes.end()) {
            throw AlreadyExistsException("Тип вклада с именем '" + name + "' уже существует");
        }

        DepositType* newDeposit = new DepositType(name, rate, bonus, strategy);
        depositTypes.push_back(std::unique_ptr<DepositType>(newDeposit));
    }

    void addClient(const std::string& firstName) {
        std::string lowerName = toLower(firstName);
        auto it = std::find_if(clients.begin(), clients.end(),
            [&lowerName](const std::unique_ptr<Client>& client) {
                return toLower(client->getFirstName()) == lowerName;
            });

        if (it != clients.end()) {
            throw AlreadyExistsException("Клиент с именем '" + firstName + "' уже существует");
        }

        Client* newClient = new Client(firstName);
        clients.push_back(std::unique_ptr<Client>(newClient));
    }

    Client* findClient(const std::string& name) {
        std::string lowerName = toLower(name);
        auto it = std::find_if(clients.begin(), clients.end(),
            [&lowerName](const std::unique_ptr<Client>& client) {
                return toLower(client->getFirstName()) == lowerName;
            });

        return (it != clients.end()) ? it->get() : nullptr;
    }

    DepositType* findDepositType(const std::string& name) {
        std::string lowerName = toLower(name);
        auto it = std::find_if(depositTypes.begin(), depositTypes.end(),
            [&lowerName](const std::unique_ptr<DepositType>& type) {
                return toLower(type->getName()) == lowerName;
            });

        return (it != depositTypes.end()) ? it->get() : nullptr;
    }

    void makeDeposit(const std::string& clientName,
        const std::string& depositName,
        double amount) {
        Client* client = findClient(clientName);
        if (!client) {
            throw ClientNotFoundException(clientName);
        }

        DepositType* type = findDepositType(depositName);
        if (!type) {
            throw DepositTypeNotFoundException(depositName);
        }

        client->openDeposit(amount, type);
    }

    double calculateClientInterest(const std::string& clientName) {
        Client* client = findClient(clientName);
        if (!client) {
            throw ClientNotFoundException(clientName);
        }

        return client->calculateInterest();
    }

    double calculateTotalInterest() {
        double total = 0.0;
        for (const auto& client : clients) {
            if (client->hasDeposit()) {
                total += client->calculateInterest();
            }
        }
        return total;
    }

    // НОВЫЙ МЕТОД: вычисление общей суммы всех вкладов
    double calculateTotalDeposits() const {
        double total = 0.0;
        for (const auto& client : clients) {
            if (client->hasDeposit()) {
                total += client->getDepositAmount();
            }
        }
        return total;
    }

    // НОВЫЙ МЕТОД: вычисление общей суммы внесенных клиентами средств (без бонусов)
    double calculateTotalInitialDeposits() const {
        double total = 0.0;
        for (const auto& client : clients) {
            if (client->hasDeposit()) {
                total += client->getInitialDepositAmount();
            }
        }
        return total;
    }

    // НОВЫЙ МЕТОД: вычисление общей суммы бонусов
    double calculateTotalBonuses() const {
        double total = 0.0;
        for (const auto& client : clients) {
            if (client->hasDeposit() && client->getDepositType()) {
                total += client->getDepositType()->getOpeningBonus();
            }
        }
        return total;
    }

    Client* findTopPayer() {
        Client* topClient = nullptr;
        double maxInterest = 0.0;

        for (const auto& client : clients) {
            if (client->hasDeposit()) {
                double interest = client->calculateInterest();
                if (interest > maxInterest) {
                    maxInterest = interest;
                    topClient = client.get();
                }
            }
        }
        return topClient;
    }

    const std::vector<std::unique_ptr<Client>>& getClients() const { return clients; }
    const std::vector<std::unique_ptr<DepositType>>& getDepositTypes() const { return depositTypes; }

    static std::string toLower(const std::string& str) {
        std::string result = str;
        std::transform(result.begin(), result.end(), result.begin(),
            [](unsigned char c) { return std::tolower(c); });
        return result;
    }

    bool clientExists(const std::string& name) const {
        std::string lowerName = toLower(name);
        return std::any_of(clients.begin(), clients.end(),
            [&lowerName](const std::unique_ptr<Client>& client) {
                return toLower(client->getFirstName()) == lowerName;
            });
    }

    bool depositTypeExists(const std::string& name) const {
        std::string lowerName = toLower(name);
        return std::any_of(depositTypes.begin(), depositTypes.end(),
            [&lowerName](const std::unique_ptr<DepositType>& type) {
                return toLower(type->getName()) == lowerName;
            });
    }
};

Bank* Bank::instance = nullptr;

double getValidatedDouble(const std::string& prompt,
    double minValue = 0.0,
    double maxValue = std::numeric_limits<double>::max()) {
    std::string input;

    std::cout << prompt;
    std::getline(std::cin, input);

    input.erase(0, input.find_first_not_of(" \t"));
    input.erase(input.find_last_not_of(" \t") + 1);

    if (input.empty()) {
        throw InvalidInputException("Ввод не может быть пустым");
    }

    bool hasDecimalPoint = false;
    bool hasDigit = false;

    for (size_t i = 0; i < input.length(); ++i) {
        char c = input[i];

        if (i == 0 && (c == '-' || c == '+')) {
            continue;
        }
        else if (std::isdigit(static_cast<unsigned char>(c))) {
            hasDigit = true;
        }
        else if (c == '.' && !hasDecimalPoint) {
            hasDecimalPoint = true;
        }
        else {
            throw InvalidInputException("Строка содержит недопустимые символы");
        }
    }

    if (!hasDigit) {
        throw InvalidInputException("Ввод не содержит цифр");
    }

    std::istringstream iss(input);
    double value;
    if (!(iss >> value)) {
        throw InvalidInputException("Не удалось преобразовать в число");
    }

    char remaining;
    if (iss >> remaining) {
        throw InvalidInputException("Ввод содержит недопустимые символы после числа");
    }

    if (value < minValue) {
        throw InvalidAmountException("Число должно быть не меньше " + std::to_string(minValue));
    }

    if (value > maxValue) {
        throw InvalidAmountException("Число слишком большое. Максимальное значение: " +
            std::to_string(maxValue));
    }

    return value;
}

std::string getValidatedString(const std::string& prompt) {
    std::string value;

    std::cout << prompt;
    std::getline(std::cin, value);

    value.erase(0, value.find_first_not_of(" \t"));
    value.erase(value.find_last_not_of(" \t") + 1);

    if (value.empty()) {
        throw InvalidInputException("Поле не может быть пустым");
    }

    return value;
}

int getValidatedMenuChoice() {
    std::string input;

    std::cout << "Выберите действие: ";
    std::getline(std::cin, input);

    input.erase(0, input.find_first_not_of(" \t"));
    input.erase(input.find_last_not_of(" \t") + 1);

    for (char c : input) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            throw InvalidInputException("Ввод должен содержать только цифры");
        }
    }

    std::istringstream iss(input);
    int choice;
    if (!(iss >> choice)) {
        throw InvalidInputException("Не удалось преобразовать в число");
    }
    if (choice < 1 || choice > 11) {
        throw InvalidInputException("Число должно быть от 1 до 11");
    }

    return choice;
}

std::string getUniqueClientName(Bank* bank, const std::string& prompt, bool mustExist = false) {
    while (true) {
        try {
            std::string name = getValidatedString(prompt);

            bool exists = bank->clientExists(name);

            if (mustExist && !exists) {
                std::cout << "Ошибка! Клиент с именем '" << name << "' не найден.\n";

                auto& clients = bank->getClients();
                if (!clients.empty()) {
                    std::cout << "Доступные клиенты:\n";
                    for (const auto& client : clients) {
                        std::cout << "  - " << client->getFirstName() << "\n";
                    }
                }
                std::cout << "Попробуйте снова.\n";
                continue;
            }
            else if (!mustExist && exists) {
                std::cout << "Ошибка! Клиент с именем '" << name << "' уже существует.\n";
                std::cout << "Пожалуйста, введите другое имя: ";
                continue;
            }

            return name;
        }
        catch (const BankException& e) {
            std::cout << "Ошибка: " << e.what() << "\n";
            std::cout << "Попробуйте снова: ";
        }
    }
}

std::string getUniqueDepositName(Bank* bank, const std::string& prompt, bool mustExist = false) {
    while (true) {
        try {
            std::string name = getValidatedString(prompt);

            bool exists = bank->depositTypeExists(name);

            if (mustExist && !exists) {
                std::cout << "Ошибка! Вклад с названием '" << name << "' не найден.\n";

                auto& depositTypes = bank->getDepositTypes();
                if (!depositTypes.empty()) {
                    std::cout << "Доступные типы вкладов:\n";
                    for (const auto& type : depositTypes) {
                        std::cout << "  - " << type->getName()
                            << " (ставка: " << type->getInterestRate()
                            << "%, бонус: " << type->getOpeningBonus() << ")\n";
                    }
                }
                std::cout << "Попробуйте снова.\n";
                continue;
            }
            else if (!mustExist && exists) {
                std::cout << "Ошибка! Вклад с названием '" << name << "' уже существует.\n";
                std::cout << "Пожалуйста, введите другое название: ";
                continue;
            }

            return name;
        }
        catch (const BankException& e) {
            std::cout << "Ошибка: " << e.what() << "\n";
            std::cout << "Попробуйте снова: ";
        }
    }
}

void showMenu() {
    std::cout << "\n=== Банковская система ===\n";
    std::cout << "1. Добавить тип вклада\n";
    std::cout << "2. Зарегистрировать клиента\n";
    std::cout << "3. Открыть вклад\n";
    std::cout << "4. Рассчитать проценты по вкладу клиента\n";
    std::cout << "5. Рассчитать общую сумму выплат по процентам\n";
    std::cout << "6. Рассчитать общую сумму вкладов\n";
    std::cout << "7. Найти клиента с максимальными процентами\n";
    std::cout << "8. Показать все типы вкладов\n";
    std::cout << "9. Показать всех клиентов\n";
    std::cout << "10. Показать все вклады\n";
    std::cout << "11. Выход\n";
}

int main() {
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);

    Bank* bank = Bank::getInstance();
    int choice;

    do {
        try {
            showMenu();
            choice = getValidatedMenuChoice();

            switch (choice) {
            case 1: {
                std::cout << "\n=== Добавление типа вклада ===\n";

                std::string name = getUniqueDepositName(bank, "Введите название вклада: ", false);

                std::cout << "Выберите стратегию расчета процентов:\n";
                std::cout << "1. Простые проценты (по умолчанию)\n";
                std::cout << "2. Сложные проценты с ежемесячной капитализацией\n";

                int strategyChoice;
                try {
                    std::string choiceInput;
                    std::cout << "Выберите стратегию (1 или 2): ";
                    std::getline(std::cin, choiceInput);
                    strategyChoice = std::stoi(choiceInput);
                }
                catch (...) {
                    strategyChoice = 1;
                }

                double rate = getValidatedDouble("Введите процентную ставку: ", 0.0, 1000.0);
                double bonus = getValidatedDouble("Введите бонусную сумму при открытии вклада (0 если нет): ", 0.0, 1000000);

                if (strategyChoice == 2) {
                    bank->addDepositType(name, rate, bonus, new CompoundInterestStrategy());
                    std::cout << "Тип вклада со сложными процентами добавлен успешно!\n";
                }
                else {
                    bank->addDepositType(name, rate, bonus, new SimpleInterestStrategy());
                    std::cout << "Тип вклада с простыми процентами добавлен успешно!\n";
                }
                break;
            }

            case 2: {
                std::cout << "\n=== Регистрация клиента ===\n";

                std::string firstName = getUniqueClientName(bank, "Введите имя клиента: ", false);

                bank->addClient(firstName);
                std::cout << "Клиент зарегистрирован успешно!\n";
                break;
            }

            case 3: {
                std::cout << "\n=== Открытие вклада ===\n";

                if (bank->getClients().empty()) {
                    std::cout << "Нет зарегистрированных клиентов. Сначала зарегистрируйте клиента.\n";
                    break;
                }

                if (bank->getDepositTypes().empty()) {
                    std::cout << "Нет типов вкладов. Сначала добавьте тип вклада.\n";
                    break;
                }

                std::cout << "\nСписок клиентов:\n";
                for (const auto& client : bank->getClients()) {
                    std::cout << "Имя: " << client->getFirstName();
                    if (client->hasDeposit()) {
                        std::cout << " (Уже есть вклад)";
                    }
                    std::cout << "\n";
                }

                std::string clientName = getUniqueClientName(bank, "\nВведите имя клиента: ", true);

                std::cout << "\nДоступные типы вкладов:\n";
                for (const auto& type : bank->getDepositTypes()) {
                    std::cout << "Вклад: " << type->getName()
                        << ", Ставка: " << type->getInterestRate() << "%"
                        << ", Бонус: " << type->getOpeningBonus()
                        << ", Стратегия: " << type->getStrategy()->getDescription() << "\n";
                }

                std::string depositName = getUniqueDepositName(bank, "\nВведите название вклада: ", true);

                double amount = getValidatedDouble("Введите сумму вклада: ", 0.0, 1000000000);

                bank->makeDeposit(clientName, depositName, amount);
                std::cout << "Вклад открыт успешно!\n";

                // Показываем детали вклада с учетом бонуса
                Client* client = bank->findClient(clientName);
                if (client && client->hasDeposit()) {
                    std::cout << "Клиент внес: " << std::fixed << std::setprecision(2)
                        << client->getInitialDepositAmount() << "\n";
                    std::cout << "Бонус банка: " << std::fixed << std::setprecision(2)
                        << client->getDepositType()->getOpeningBonus() << "\n";
                    std::cout << "Общая сумма на вкладе: " << std::fixed << std::setprecision(2)
                        << client->getDepositAmount() << "\n";
                }
                break;
            }

            case 4: {
                std::cout << "\n=== Расчет процентов по вкладу ===\n";

                if (bank->getClients().empty()) {
                    std::cout << "Нет зарегистрированных клиентов.\n";
                    break;
                }

                std::cout << "\nСписок клиентов:\n";
                for (const auto& client : bank->getClients()) {
                    client->displayInfo();
                    std::cout << "\n";
                }

                std::string clientName = getUniqueClientName(bank, "\nВведите имя клиента: ", true);

                double interest = bank->calculateClientInterest(clientName);

                if (interest > 0) {
                    std::cout << "Сумма процентов по вкладу: "
                        << std::fixed << std::setprecision(2) << interest << "\n";
                }
                else {
                    std::cout << "У клиента '" << clientName << "' нет открытого вклада.\n";
                }
                break;
            }

            case 5: {
                std::cout << "\n=== Общая сумма выплат по процентам ===\n";

                if (bank->getClients().empty()) {
                    std::cout << "Нет зарегистрированных клиентов.\n";
                    break;
                }

                double totalInterest = bank->calculateTotalInterest();
                if (totalInterest > 0) {
                    std::cout << "Общая сумма выплат по процентам: "
                        << std::fixed << std::setprecision(2) << totalInterest << "\n";
                }
                else {
                    std::cout << "Нет открытых вкладов для расчета процентов.\n";
                }
                break;
            }

            case 6: {
                std::cout << "\n=== Общая сумма вкладов ===\n";

                if (bank->getClients().empty()) {
                    std::cout << "Нет зарегистрированных клиентов.\n";
                    break;
                }

                double totalDeposits = bank->calculateTotalDeposits();
                double totalInitial = bank->calculateTotalInitialDeposits();
                double totalBonuses = bank->calculateTotalBonuses();

                if (totalDeposits > 0) {
                    std::cout << "Общая сумма внесенных клиентами средств: "
                        << std::fixed << std::setprecision(2) << totalInitial << "\n";
                    std::cout << "Общая сумма бонусов банка: "
                        << std::fixed << std::setprecision(2) << totalBonuses << "\n";
                    std::cout << "Общая сумма всех вкладов (с учетом бонусов): "
                        << std::fixed << std::setprecision(2) << totalDeposits << "\n";
                }
                else {
                    std::cout << "Нет открытых вкладов.\n";
                }
                break;
            }

            case 7: {
                std::cout << "\n=== Поиск клиента с максимальными процентами ===\n";

                Client* topClient = bank->findTopPayer();
                if (topClient) {
                    double interest = topClient->calculateInterest();
                    std::cout << "Клиент с максимальными процентами: " << topClient->getFirstName() << "\n";
                    std::cout << "Сумма процентов: " << std::fixed << std::setprecision(2) << interest << "\n";
                }
                else {
                    std::cout << "Нет клиентов с открытыми вкладами.\n";
                }
                break;
            }

            case 8: {
                std::cout << "\n=== Типы вкладов ===\n";
                auto& depositTypes = bank->getDepositTypes();
                if (depositTypes.empty()) {
                    std::cout << "Нет добавленных типов вкладов.\n";
                }
                else {
                    for (const auto& type : depositTypes) {
                        type->displayInfo();
                        std::cout << "\n";
                    }
                }
                break;
            }

            case 9: {
                std::cout << "\n=== Клиенты ===\n";
                auto& clients = bank->getClients();
                if (clients.empty()) {
                    std::cout << "Нет зарегистрированных клиентов.\n";
                }
                else {
                    for (const auto& client : clients) {
                        client->displayInfo();
                        std::cout << "\n";
                    }
                }
                break;
            }

            case 10: {
                std::cout << "\n=== Открытые вклады ===\n";
                bool hasDeposits = false;
                for (const auto& client : bank->getClients()) {
                    if (client->hasDeposit()) {
                        hasDeposits = true;
                        double interest = client->calculateInterest();
                        std::cout << "Клиент: " << client->getFirstName();
                        std::cout << ", Вклад: " << client->getDepositType()->getName();
                        std::cout << ", Внесено: " << std::fixed << std::setprecision(2)
                            << client->getInitialDepositAmount();
                        std::cout << ", Бонус: " << std::fixed << std::setprecision(2)
                            << client->getDepositType()->getOpeningBonus();
                        std::cout << ", Общая сумма: " << std::fixed << std::setprecision(2)
                            << client->getDepositAmount();
                        std::cout << ", Проценты: " << interest << "\n";
                    }
                }
                if (!hasDeposits) {
                    std::cout << "Нет открытых вкладов.\n";
                }
                break;
            }

            case 11:
                std::cout << "Выход из программы...\n";
                break;
            }

        }
        catch (const BankException& e) {
            std::cout << "Ошибка: " << e.what() << "\n";
        }
        catch (const std::exception& e) {
            std::cout << "Неизвестная ошибка: " << e.what() << "\n";
        }
        catch (...) {
            std::cout << "Критическая ошибка!\n";
        }

    } while (choice != 11);

    delete bank;
    return 0;
}